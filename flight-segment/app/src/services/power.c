/* SPDX-License-Identifier: Apache-2.0 */

#include "power.h"

#include <errno.h>

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include "fdir.h"

LOG_MODULE_REGISTER(power, CONFIG_LOG_DEFAULT_LEVEL);

/*
 * FDIR subsystem / error codes for the power domain. BAC_FDIR_SS_EPS_RAIL
 * matches the id used by the rail-health monitor in eps_node.c so the SBC
 * bridge maps both to the same subsystem; the error code distinguishes a
 * power-up PGOOD timeout from the monitor's runtime PGOOD-lost edge.
 * `context` carries the rail id (1 = VREG_1, 2 = VREG_2).
 */
#define BAC_FDIR_SS_EPS_RAIL            0x10
#define BAC_FDIR_ERR_RAIL_PGOOD_TIMEOUT 0x0002

/*
 * Devicetree-bound rail GPIOs (see bac/eps_stm32f405.dts). All ACTIVE_HIGH:
 * driving the EN output active turns the rail on.
 *   vreg1_en (PC0)  -> VREG_1 = 5V_MAIN   (PGOOD on PC2)
 *   vreg2_en (PC3)  -> VREG_2 = 3V3_MAIN  (PGOOD on PC1)
 *   aux_3v3_en (PB0)-> 3V3_AUX            (no PGOOD line)
 */
static const struct gpio_dt_spec vreg1_en = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg1_en), gpios);
static const struct gpio_dt_spec vreg2_en = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg2_en), gpios);
static const struct gpio_dt_spec aux_en = GPIO_DT_SPEC_GET(DT_NODELABEL(aux_3v3_en), gpios);
static const struct gpio_dt_spec vreg1_pg = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg1_pgood), gpios);
static const struct gpio_dt_spec vreg2_pg = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg2_pgood), gpios);

/*
 * Charger (BQ25306) and load-switch (TPS1HB08) control. chg_stb (PA1,
 * ACTIVE_HIGH) asserts charger standby when high; the module pulls it low so
 * the charger is enabled by default. chg_stat (PA0) is the open-drain STAT
 * line: low = charging, high (external pull-up) = idle/complete/fault, so the
 * "charging" sense is the inverse of the raw level. lsw_dia_en (PA2) enables
 * the load-switch SNS diagnostics; lsw_sel (PA3) selects the diagnostics
 * channel. The load switch's main on/off is gated by the deployment-switch
 * inhibit hardware, not by these pins.
 */
static const struct gpio_dt_spec chg_stb = GPIO_DT_SPEC_GET(DT_NODELABEL(chg_stb), gpios);
static const struct gpio_dt_spec chg_stat = GPIO_DT_SPEC_GET(DT_NODELABEL(chg_stat), gpios);
static const struct gpio_dt_spec lsw_dia_en = GPIO_DT_SPEC_GET(DT_NODELABEL(lsw_dia_en), gpios);
static const struct gpio_dt_spec lsw_sel = GPIO_DT_SPEC_GET(DT_NODELABEL(lsw_sel), gpios);

/* Commanded charger-enable state (mirrors BAC_PWR_ST_CHG_EN). */
static atomic_t chg_en;

/*
 * Commanded enable state (BAC_PWR_ST_*_EN bits), held in an atomic so the HK
 * builder can read it from its own thread.
 */
static atomic_t en_bits;

/*
 * Serializes the compound "drive EN/STB GPIO + update the bookkeeping bit"
 * operations. The rail/charger setters are called concurrently from the
 * telecommand thread, the rail-health monitor (recovery), and bac_eps_set_mode,
 * so the GPIO write and the en_bits/chg_en update must be one atomic section to
 * keep the physical pin and the reported state consistent. Priority-inheriting
 * (Zephyr k_mutex) so the high-priority monitor is not blocked unboundedly.
 */
K_MUTEX_DEFINE(rail_lock);

/* PGOOD poll granularity during the power-up wait. */
#define PGOOD_POLL_STEP_MS 5

static int wait_pgood(const struct gpio_dt_spec *pg, const char *name, uint32_t rail_id)
{
	const int timeout = CONFIG_BAC_RAIL_PGOOD_TIMEOUT_MS;

	for (int waited = 0; waited <= timeout; waited += PGOOD_POLL_STEP_MS) {
		if (gpio_pin_get_dt(pg) > 0) {
			return 0;
		}
		k_sleep(K_MSEC(PGOOD_POLL_STEP_MS));
	}

	LOG_ERR("%s: PGOOD not asserted within %d ms", name, timeout);
	bac_fdir_send(BAC_FDIR_ERROR, BAC_FDIR_SS_EPS_RAIL, BAC_FDIR_ERR_RAIL_PGOOD_TIMEOUT,
		      rail_id);
	return -ETIMEDOUT;
}

int bac_power_rails_up(void)
{
	int ret = 0;

	if (!gpio_is_ready_dt(&vreg1_en) || !gpio_is_ready_dt(&vreg2_en) ||
	    !gpio_is_ready_dt(&aux_en) || !gpio_is_ready_dt(&vreg1_pg) ||
	    !gpio_is_ready_dt(&vreg2_pg)) {
		LOG_ERR("power rail GPIOs not ready");
		return -ENODEV;
	}

	/* Start from a known state. The two switchable regulator rails start
	 * deasserted; 3V3_AUX is configured ACTIVE and is never driven inactive,
	 * because it may feed the MCU's own supply (the LDO bootstrap rail) and
	 * deasserting it even momentarily could brown out the running firmware. */
	(void)gpio_pin_configure_dt(&vreg1_en, GPIO_OUTPUT_INACTIVE);
	(void)gpio_pin_configure_dt(&vreg2_en, GPIO_OUTPUT_INACTIVE);
	(void)gpio_pin_configure_dt(&aux_en, GPIO_OUTPUT_ACTIVE);
	(void)gpio_pin_configure_dt(&vreg1_pg, GPIO_INPUT);
	(void)gpio_pin_configure_dt(&vreg2_pg, GPIO_INPUT);
	atomic_clear(&en_bits);
	atomic_or(&en_bits, BAC_PWR_ST_AUX_EN);

	/* Then the two regulator rails, each confirmed by PGOOD before moving on. */

	(void)gpio_pin_set_dt(&vreg1_en, 1);
	atomic_or(&en_bits, BAC_PWR_ST_VREG1_EN);
	if (wait_pgood(&vreg1_pg, "VREG_1 (5V)", 1U) != 0) {
		ret = -ETIMEDOUT;
	}

	(void)gpio_pin_set_dt(&vreg2_en, 1);
	atomic_or(&en_bits, BAC_PWR_ST_VREG2_EN);
	if (wait_pgood(&vreg2_pg, "VREG_2 (3V3)", 2U) != 0) {
		ret = -ETIMEDOUT;
	}

	/* Charger: configure STB (output) + STAT (input), leave charging
	 * enabled. Load switch: enable the SNS diagnostics path so the
	 * current/temperature sense is available. Both are best-effort and do
	 * not gate the rail power-up result. */
	if (gpio_is_ready_dt(&chg_stb) && gpio_is_ready_dt(&chg_stat)) {
		(void)gpio_pin_configure_dt(&chg_stb, GPIO_OUTPUT_INACTIVE);
		(void)gpio_pin_configure_dt(&chg_stat, GPIO_INPUT);
		(void)bac_power_set_charger(true);
	}
	if (gpio_is_ready_dt(&lsw_dia_en) && gpio_is_ready_dt(&lsw_sel)) {
		(void)gpio_pin_configure_dt(&lsw_sel, GPIO_OUTPUT_INACTIVE);
		(void)gpio_pin_configure_dt(&lsw_dia_en, GPIO_OUTPUT_INACTIVE);
		(void)bac_power_set_lsw_diag(true);
	}

	LOG_INF("power-up sequence done (rail_state=0x%02x)", bac_power_rail_state());
	return ret;
}

int bac_power_set_rail(enum bac_pwr_rail rail, bool on)
{
	const struct gpio_dt_spec *en;
	atomic_val_t bit;
	int ret;

	switch (rail) {
	case BAC_RAIL_5V_MAIN:
		en = &vreg1_en;
		bit = BAC_PWR_ST_VREG1_EN;
		break;
	case BAC_RAIL_3V3_MAIN:
		en = &vreg2_en;
		bit = BAC_PWR_ST_VREG2_EN;
		break;
	case BAC_RAIL_3V3_AUX:
		en = &aux_en;
		bit = BAC_PWR_ST_AUX_EN;
		break;
	default:
		/* VBAT is gated by the load switch, not a regulator EN line. */
		return -EINVAL;
	}

	if (!gpio_is_ready_dt(en)) {
		return -ENODEV;
	}

	/* GPIO write + bit update as one critical section so the pin and the
	 * reported state never disagree under concurrent callers. */
	k_mutex_lock(&rail_lock, K_FOREVER);
	ret = gpio_pin_set_dt(en, on ? 1 : 0);
	if (ret == 0) {
		if (on) {
			atomic_or(&en_bits, bit);
		} else {
			atomic_and(&en_bits, ~bit);
		}
	}
	k_mutex_unlock(&rail_lock);

	if (ret != 0) {
		LOG_ERR("rail %d set %s failed: %d", (int)rail, on ? "on" : "off", ret);
		return ret;
	}
	LOG_INF("rail %d -> %s", (int)rail, on ? "ON" : "OFF");
	return 0;
}

int bac_power_set_charger(bool enable)
{
	int ret;

	if (!gpio_is_ready_dt(&chg_stb)) {
		return -ENODEV;
	}

	/* STB high asserts standby; enable means drive STB low. */
	k_mutex_lock(&rail_lock, K_FOREVER);
	ret = gpio_pin_set_dt(&chg_stb, enable ? 0 : 1);
	if (ret == 0) {
		atomic_set(&chg_en, enable ? 1 : 0);
	}
	k_mutex_unlock(&rail_lock);

	if (ret != 0) {
		LOG_ERR("charger STB set failed: %d", ret);
		return ret;
	}
	LOG_INF("charger %s", enable ? "ENABLED" : "STANDBY");
	return 0;
}

bool bac_power_charging(void)
{
	if (!gpio_is_ready_dt(&chg_stat)) {
		return false;
	}
	/* STAT is open-drain: low (logical 0) means charging. */
	return gpio_pin_get_dt(&chg_stat) == 0;
}

int bac_power_set_lsw_diag(bool enable)
{
	int ret;

	if (!gpio_is_ready_dt(&lsw_dia_en)) {
		return -ENODEV;
	}

	ret = gpio_pin_set_dt(&lsw_dia_en, enable ? 1 : 0);
	if (ret != 0) {
		LOG_ERR("load-switch diag set failed: %d", ret);
		return ret;
	}

	LOG_INF("load-switch diagnostics %s", enable ? "on" : "off");
	return 0;
}

uint8_t bac_power_rail_state(void)
{
	uint8_t st = (uint8_t)atomic_get(&en_bits);

	if (gpio_is_ready_dt(&vreg1_pg) && gpio_pin_get_dt(&vreg1_pg) > 0) {
		st |= BAC_PWR_ST_VREG1_PGOOD;
	}
	if (gpio_is_ready_dt(&vreg2_pg) && gpio_pin_get_dt(&vreg2_pg) > 0) {
		st |= BAC_PWR_ST_VREG2_PGOOD;
	}
	if (atomic_get(&chg_en) != 0) {
		st |= BAC_PWR_ST_CHG_EN;
	}
	if (bac_power_charging()) {
		st |= BAC_PWR_ST_CHARGING;
	}
	return st;
}
