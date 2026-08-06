/* SPDX-License-Identifier: Apache-2.0 */

#include "eps_node.h"

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <bac/msg_defs.h>
#include <bac/node_ids.h>

#include "csp_setup.h"
#include "services/command.h"
#include "services/fdir.h"
#include "services/heartbeat.h"
#include "services/hk.h"
#include "services/param.h"
#include "services/power.h"
#include "services/pwr_alert.h"
#include "services/sync.h"
#include "services/timekeep.h"

LOG_MODULE_REGISTER(eps_node, CONFIG_LOG_DEFAULT_LEVEL);

/*
 * Devicetree-bound GPIOs (see bac/eps_stm32f405.dts).
 *
 *   can2_stb  / can2_shdn  : TCAN334G #2 control. Both ACTIVE_LOW.
 *                            Board pulls up by default, so firmware must
 *                            drive them low to bring CAN2 out of standby.
 *   eps_ok                 : EPS_OK system signal (PA7, ACTIVE_HIGH).
 *                            Driven high by the rail-health monitor when
 *                            both regulator rails report PGOOD.
 *   vreg_1_pgood/2_pgood   : Inputs from the buck regulator module on
 *                            PC2 / PC1 (ACTIVE_HIGH from the module).
 *   led0                   : User LED on PA15. Used as a visual state
 *                            indicator (init blink / nominal solid /
 *                            safe fast blink).
 */
static const struct gpio_dt_spec can2_stb = GPIO_DT_SPEC_GET(DT_NODELABEL(can2_stb), gpios);
static const struct gpio_dt_spec can2_shdn = GPIO_DT_SPEC_GET(DT_NODELABEL(can2_shdn), gpios);
static const struct gpio_dt_spec eps_ok = GPIO_DT_SPEC_GET(DT_NODELABEL(eps_ok), gpios);
static const struct gpio_dt_spec vreg1_pgood = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg1_pgood), gpios);
static const struct gpio_dt_spec vreg2_pgood = GPIO_DT_SPEC_GET(DT_NODELABEL(vreg2_pgood), gpios);
static const struct gpio_dt_spec safe_mode_in = GPIO_DT_SPEC_GET(DT_NODELABEL(safe_mode_in), gpios);
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/*
 * EPS operating mode (enum bac_node_state). Held in an atomic so the HK
 * builder and the command handler can read/update it from their own threads.
 * NOMINAL at boot; SAFE sheds the non-essential 5V rail (see bac_eps_set_mode).
 */
static atomic_t node_mode;

/*
 * Serializes a mode transition (the compare + store + power-policy action) so
 * concurrent callers (the telecommand thread and the rail-health monitor)
 * cannot interleave and leave node_mode and the 5V rail inconsistent.
 */
K_MUTEX_DEFINE(mode_lock);

/*
 * Visual LED state. Updated atomically from the rail-health monitor and
 * the bring-up code; consumed by `led_state_task` to choose the blink
 * pattern. Encoded as an int so it fits in an `atomic_t`.
 */
enum bac_eps_led_state {
	BAC_EPS_LED_INIT = 0,    /* slow blink (500 ms toggle), during bring-up */
	BAC_EPS_LED_NOMINAL = 1, /* solid on, EPS_OK asserted                  */
	BAC_EPS_LED_SAFE = 2,    /* fast blink (100 ms toggle), EPS_OK low     */
};

static atomic_t led_state;

/*
 * Subsystem / error-code constants for FDIR alerts raised from this
 * module. Per the FDIR helper contract (`bac_fdir_send` in fdir.h) each
 * call site picks its own integers; the comments below document the
 * mapping so the SBC bridge can map them to F Prime EVRs.
 *
 *   BAC_FDIR_SS_EPS_RAIL — subsystem id used for the regulator rails.
 *   BAC_FDIR_ERR_RAIL_LOST — PGOOD edge from high to low.
 *   `context` carries the rail id (1 = VREG_1, 2 = VREG_2).
 *
 *   BAC_FDIR_SS_EPS_CAN — subsystem id used for CAN bus health.
 *   BAC_FDIR_ERR_CAN_DEGRADED — `can_get_state()` left ERROR_ACTIVE
 *                               (ERROR_WARNING or ERROR_PASSIVE).
 *   BAC_FDIR_ERR_CAN_BUS_OFF — `can_get_state()` reached BUS_OFF.
 *   `context` carries the raw enum value of the new state.
 */
#define BAC_FDIR_SS_EPS_RAIL      0x10
#define BAC_FDIR_ERR_RAIL_LOST    0x0001
#define BAC_FDIR_SS_EPS_CAN       0x11
#define BAC_FDIR_ERR_CAN_DEGRADED 0x0001
#define BAC_FDIR_ERR_CAN_BUS_OFF  0x0002

static const struct device *const canbus_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

#define LED_STACK_SIZE 384
#define LED_PRIORITY   14

/* 1024 to match the other CSP-using threads: the monitor calls bac_fdir_send
 * (csp_connect/buffer/send) and logs with varargs, which 768 left thin. */
#define RAIL_MON_STACK_SIZE 1024
#define RAIL_MON_PRIORITY   7

static K_THREAD_STACK_DEFINE(led_stack, LED_STACK_SIZE);
static struct k_thread led_thread_data;
static K_THREAD_STACK_DEFINE(rail_mon_stack, RAIL_MON_STACK_SIZE);
static struct k_thread rail_mon_thread_data;

static int eps_exec_cmd(const struct bac_cmd_msg *cmd)
{
	switch (cmd->cmd_id) {
	case BAC_CMD_SET_RAIL:
		return bac_power_set_rail((enum bac_pwr_rail)cmd->payload[0],
					  cmd->payload[1] != 0U);
	case BAC_CMD_SET_CHARGER:
		return bac_power_set_charger(cmd->payload[0] != 0U);
	case BAC_CMD_SET_LSW_DIAG:
		return bac_power_set_lsw_diag(cmd->payload[0] != 0U);
	case BAC_CMD_ENTER_SAFE:
		bac_eps_set_mode(BAC_STATE_SAFE);
		return 0;
	case BAC_CMD_EXIT_SAFE:
		bac_eps_set_mode(BAC_STATE_NOMINAL);
		return 0;
	default:
		return -ENOTSUP;
	}
}

enum bac_node_state bac_eps_get_mode(void)
{
	return (enum bac_node_state)atomic_get(&node_mode);
}

/*
 * Apply the power policy for a mode. NOTE: this is a fixed policy, not a
 * targeted fault mitigation. SAFE always sheds the 5V rail (treated as
 * non-essential) and keeps 3V3 + AUX (the bus and MCU rails); NOMINAL restores
 * 5V. So if SAFE is entered because the 3V3 rail failed, the response still
 * sheds the healthy 5V rail and does nothing to the failed 3V3 rail beyond
 * reporting it. The rail-health monitor skips recovery for a rail that is
 * commanded off, so shedding 5V does not fight the monitor. Called under
 * mode_lock.
 */
static void apply_mode_policy(enum bac_node_state mode)
{
	switch (mode) {
	case BAC_STATE_SAFE:
		LOG_WRN("entering SAFE mode (shedding 5V rail)");
		(void)bac_power_set_rail(BAC_RAIL_5V_MAIN, false);
		atomic_set(&led_state, (atomic_val_t)BAC_EPS_LED_SAFE);
		break;
	case BAC_STATE_NOMINAL:
		LOG_INF("returning to NOMINAL (restoring 5V rail)");
		(void)bac_power_set_rail(BAC_RAIL_5V_MAIN, true);
		break;
	default:
		break;
	}
}

void bac_eps_set_mode(enum bac_node_state mode)
{
	k_mutex_lock(&mode_lock, K_FOREVER);
	if (mode != (enum bac_node_state)atomic_get(&node_mode)) {
		atomic_set(&node_mode, (atomic_val_t)mode);
		apply_mode_policy(mode);
	}
	k_mutex_unlock(&mode_lock);
}

/*
 * Handle one regulator rail in the monitor loop: autonomous recovery.
 * If the rail is commanded on but PGOOD is low, re-assert the enable up to
 * CONFIG_BAC_RAIL_RECOVERY_RETRIES times; if it still does not come back,
 * raise an FDIR alert once and drop to safe mode. A rail that is commanded
 * off (e.g. 5V shed in safe mode) is left alone — its PGOOD is low by design.
 */
static void handle_rail(enum bac_pwr_rail rail, uint8_t en_mask, bool pg, int *fail_count,
			const char *name, uint32_t rail_id)
{
	/* A rail commanded off (e.g. 5V shed in safe mode) has PGOOD low by
	 * design, so skip recovery for it. cppcheck folds bac_power_rail_state()
	 * to 0 through the !CONFIG_BAC_POWER_RAILS stub, a config this EPS-only
	 * file is never compiled in, hence the suppression. */
	/* cppcheck-suppress knownConditionTrueFalse */
	if ((bac_power_rail_state() & en_mask) == 0U) {
		*fail_count = 0;
		return;
	}

	if (pg) {
		if (*fail_count > 0) {
			LOG_INF("%s PGOOD recovered", name);
		}
		*fail_count = 0;
		return;
	}

	if (*fail_count < CONFIG_BAC_RAIL_RECOVERY_RETRIES) {
		(*fail_count)++;
		LOG_WRN("%s PGOOD low — recovery attempt %d/%d", name, *fail_count,
			CONFIG_BAC_RAIL_RECOVERY_RETRIES);
		(void)bac_power_set_rail(rail, true);
	} else if (*fail_count == CONFIG_BAC_RAIL_RECOVERY_RETRIES) {
		(*fail_count)++; /* latch so the alert and safing fire only once */
		LOG_ERR("%s PGOOD lost after %d retries — entering safe mode", name,
			CONFIG_BAC_RAIL_RECOVERY_RETRIES);
		bac_fdir_send(BAC_FDIR_ERROR, BAC_FDIR_SS_EPS_RAIL, BAC_FDIR_ERR_RAIL_LOST,
			      rail_id);
		bac_eps_set_mode(BAC_STATE_SAFE);
	}
}

static void led_apply(enum bac_eps_led_state state)
{
	switch (state) {
	case BAC_EPS_LED_NOMINAL:
		(void)gpio_pin_set_dt(&led, 1);
		k_sleep(K_MSEC(1000));
		break;
	case BAC_EPS_LED_SAFE:
		(void)gpio_pin_toggle_dt(&led);
		k_sleep(K_MSEC(100));
		break;
	case BAC_EPS_LED_INIT:
	default:
		(void)gpio_pin_toggle_dt(&led);
		k_sleep(K_MSEC(500));
		break;
	}
}

static void led_state_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (!gpio_is_ready_dt(&led)) {
		LOG_WRN("LED GPIO not ready; visual state indicator disabled");
		return;
	}
	if (gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE) != 0) {
		LOG_WRN("LED GPIO configure failed; visual state indicator disabled");
		return;
	}

	while (1) {
		led_apply((enum bac_eps_led_state)atomic_get(&led_state));
	}
}

static int enable_can2(void)
{
	int ret;

	if (!gpio_is_ready_dt(&can2_stb) || !gpio_is_ready_dt(&can2_shdn)) {
		LOG_ERR("CAN2 control GPIOs not ready");
		return -ENODEV;
	}

	/* GPIO_OUTPUT_ACTIVE on an ACTIVE_LOW pin drives the line low,
	 * which takes the TCAN334G out of standby and out of shutdown. */
	ret = gpio_pin_configure_dt(&can2_stb, GPIO_OUTPUT_ACTIVE);
	if (ret != 0) {
		LOG_ERR("CAN2 STB configure failed: %d", ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(&can2_shdn, GPIO_OUTPUT_ACTIVE);
	if (ret != 0) {
		LOG_ERR("CAN2 SHDN configure failed: %d", ret);
		return ret;
	}

	LOG_INF("CAN2 enabled (STB and SHDN driven low)");
	return 0;
}

static int rail_monitor_init(void)
{
	int ret;

	if (!gpio_is_ready_dt(&eps_ok) || !gpio_is_ready_dt(&vreg1_pgood) ||
	    !gpio_is_ready_dt(&vreg2_pgood)) {
		LOG_ERR("EPS_OK / VREG PGOOD GPIOs not ready");
		return -ENODEV;
	}

	ret = gpio_pin_configure_dt(&eps_ok, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		LOG_ERR("EPS_OK GPIO configure failed: %d", ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(&vreg1_pgood, GPIO_INPUT);
	if (ret != 0) {
		LOG_ERR("VREG_1_PGOOD configure failed: %d", ret);
		return ret;
	}
	ret = gpio_pin_configure_dt(&vreg2_pgood, GPIO_INPUT);
	if (ret != 0) {
		LOG_ERR("VREG_2_PGOOD configure failed: %d", ret);
		return ret;
	}

	if (gpio_is_ready_dt(&safe_mode_in)) {
		ret = gpio_pin_configure_dt(&safe_mode_in, GPIO_INPUT);
		if (ret != 0) {
			LOG_WRN("SAFE_MODE input configure failed: %d (safe-mode input ignored)",
				ret);
		}
	}

	return 0;
}

static void can_state_check(enum can_state *prev_state)
{
	enum can_state state;
	struct can_bus_err_cnt err_cnt;
	int ret;

	if (!device_is_ready(canbus_dev)) {
		return;
	}

	ret = can_get_state(canbus_dev, &state, &err_cnt);
	if (ret != 0) {
		return;
	}

	if (state == *prev_state) {
		return;
	}

	/* Edge transition only. We map the Zephyr CAN state hierarchy onto
	 * BAC FDIR severity: ERROR_WARNING / ERROR_PASSIVE are warnings,
	 * BUS_OFF is an error (the controller is no longer transmitting
	 * frames). Recovery back to ERROR_ACTIVE logs only. STOPPED is
	 * treated as a transient state and ignored. */
	switch (state) {
	case CAN_STATE_ERROR_WARNING:
	case CAN_STATE_ERROR_PASSIVE:
		LOG_WRN("CAN state degraded: %d (tx_err=%u rx_err=%u)", (int)state,
			err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
		bac_fdir_send(BAC_FDIR_WARNING, BAC_FDIR_SS_EPS_CAN, BAC_FDIR_ERR_CAN_DEGRADED,
			      (uint32_t)state);
		break;
	case CAN_STATE_BUS_OFF:
		LOG_ERR("CAN state BUS_OFF (tx_err=%u rx_err=%u)", err_cnt.tx_err_cnt,
			err_cnt.rx_err_cnt);
		bac_fdir_send(BAC_FDIR_ERROR, BAC_FDIR_SS_EPS_CAN, BAC_FDIR_ERR_CAN_BUS_OFF,
			      (uint32_t)state);
		/* Primary bus down: fail over to the redundant CAN (one-way). */
		bac_csp_failover();
		break;
	case CAN_STATE_ERROR_ACTIVE:
		if (*prev_state != CAN_STATE_STOPPED) {
			LOG_INF("CAN state recovered to ERROR_ACTIVE");
		}
		break;
	case CAN_STATE_STOPPED:
	default:
		break;
	}

	*prev_state = state;
}

static void rail_monitor_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* Per-rail consecutive-fail counters drive autonomous recovery in
	 * handle_rail(); they persist across poll iterations. */
	int fail1 = 0;
	int fail2 = 0;
	bool prev_safe_in = false;
	enum can_state prev_can_state = CAN_STATE_ERROR_ACTIVE;
#if defined(CONFIG_BAC_PWR_ALERT)
	/* Decimate the power-threshold check down from the monitor poll rate. */
	int pwr_div = 0;
	const int pwr_div_max =
		(CONFIG_BAC_PWR_ALERT_INTERVAL_MS / CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS) > 1
			? (CONFIG_BAC_PWR_ALERT_INTERVAL_MS / CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS)
			: 1;
#endif

	if (rail_monitor_init() != 0) {
		LOG_WRN("Rail monitor disabled (init failed)");
		return;
	}

	LOG_INF("Rail monitor started — interval %d ms", CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS);

	while (1) {
		const bool pg1 = gpio_pin_get_dt(&vreg1_pgood) > 0;
		const bool pg2 = gpio_pin_get_dt(&vreg2_pgood) > 0;

		/* OBC SAFE_MODE input: force SAFE only on the rising edge. A
		 * held-high line must not re-enter SAFE every poll, or it would
		 * fight an operator EXIT_SAFE telecommand (the 5V rail would flap).
		 * Exit stays telecommand-only; re-entry needs a new assertion edge. */
		if (gpio_is_ready_dt(&safe_mode_in)) {
			const bool safe_in = gpio_pin_get_dt(&safe_mode_in) > 0;

			if (safe_in && !prev_safe_in) {
				LOG_WRN("SAFE_MODE input asserted by OBC (rising edge)");
				bac_eps_set_mode(BAC_STATE_SAFE);
			}
			prev_safe_in = safe_in;
		}

		/* Autonomous per-rail recovery: re-enable on PGOOD loss, then
		 * raise FDIR and drop to safe mode if it does not come back. */
		handle_rail(BAC_RAIL_5V_MAIN, BAC_PWR_ST_VREG1_EN, pg1, &fail1, "VREG_1 (5V)", 1U);
		handle_rail(BAC_RAIL_3V3_MAIN, BAC_PWR_ST_VREG2_EN, pg2, &fail2, "VREG_2 (3V3)",
			    2U);

		can_state_check(&prev_can_state);

#if defined(CONFIG_BAC_PWR_ALERT)
		if (++pwr_div >= pwr_div_max) {
			pwr_div = 0;
			bac_pwr_alert_check();
		}
#endif

		/* EPS_OK requires every commanded-on rail to report PGOOD. In
		 * safe mode the 5V rail is intentionally shed, so it does not gate
		 * EPS_OK; otherwise both rails must be good. Derived from the live
		 * PGOOD reads and the mode (not the rail-state byte) so the logic
		 * does not depend on a value cppcheck folds via the power stub. */
		const bool in_safe = bac_eps_get_mode() == BAC_STATE_SAFE;
		const bool ok = in_safe ? pg2 : (pg1 && pg2);
		(void)gpio_pin_set_dt(&eps_ok, ok ? 1 : 0);

		atomic_set(&led_state, (in_safe || !ok) ? (atomic_val_t)BAC_EPS_LED_SAFE
							: (atomic_val_t)BAC_EPS_LED_NOMINAL);

		k_sleep(K_MSEC(CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS));
	}
}

void bac_eps_node_run(void)
{
	LOG_INF("EPS node starting, CSP address %d, peer %d", BAC_NODE_EPS, BAC_NODE_SBC);

	atomic_set(&led_state, (atomic_val_t)BAC_EPS_LED_INIT);
	atomic_set(&node_mode, (atomic_val_t)BAC_STATE_NOMINAL);

	/* LED indicator first so the user has feedback during the rest of init. */
	k_thread_create(&led_thread_data, led_stack, K_THREAD_STACK_SIZEOF(led_stack),
			led_state_task, NULL, NULL, NULL, LED_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&led_thread_data, "eps_led");

	/* CAN1 is enabled by hardware pull-down on STB and SHDN. Only CAN2
	 * needs an active drive to leave standby. */
	if (enable_can2() != 0) {
		LOG_WRN("CAN2 not available; continuing with CAN1 only");
	}

	/* Bring the regulator rails up under firmware control before the
	 * monitor and services start, so telemetry reflects powered rails.
	 * Non-fatal: a PGOOD timeout already logs and raises an FDIR alert,
	 * and the rail-health monitor keeps watching either way. Guarded with
	 * #if (not IS_ENABLED) so the stub call is compiled out cleanly when
	 * rail control is off. */
#if defined(CONFIG_BAC_POWER_RAILS)
	if (bac_power_rails_up() != 0) {
		LOG_WRN("power-up sequence incomplete (a rail did not reach PGOOD)");
	}
#endif

	bac_heartbeat_tx_start();
	bac_hk_server_start();
	bac_hk_publish_start();
	bac_cmd_server_start(BAC_NODE_EPS, eps_exec_cmd);
	bac_time_server_start();
	bac_sync_server_start();
	bac_param_server_start();

	/* The rail monitor takes over `led_state` from here on. Until it
	 * gets its first reading it leaves the LED in BAC_EPS_LED_INIT
	 * (blink), which doubles as a "monitor not yet observed PGOOD"
	 * indicator if the GPIOs are unreachable. */
	k_thread_create(&rail_mon_thread_data, rail_mon_stack,
			K_THREAD_STACK_SIZEOF(rail_mon_stack), rail_monitor_task, NULL, NULL, NULL,
			RAIL_MON_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&rail_mon_thread_data, "eps_rail_mon");

	LOG_INF("EPS node init complete");

	/* Services run in their own threads. Park the main thread. */
	while (1) {
		k_sleep(K_FOREVER);
	}
}
