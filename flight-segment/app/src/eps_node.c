/* SPDX-License-Identifier: Apache-2.0 */

#include "eps_node.h"

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <bac/msg_defs.h>
#include <bac/node_ids.h>

#include "services/fdir.h"
#include "services/heartbeat.h"
#include "services/hk.h"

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
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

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

#define RAIL_MON_STACK_SIZE 768
#define RAIL_MON_PRIORITY   7

static K_THREAD_STACK_DEFINE(led_stack, LED_STACK_SIZE);
static struct k_thread led_thread_data;
static K_THREAD_STACK_DEFINE(rail_mon_stack, RAIL_MON_STACK_SIZE);
static struct k_thread rail_mon_thread_data;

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

	/* Track previous PGOOD states so we only fire FDIR on edges, not
	 * on every poll iteration. Both start `true` so the first observed
	 * down transition produces an alert. */
	bool prev_pg1 = true;
	bool prev_pg2 = true;
	enum can_state prev_can_state = CAN_STATE_ERROR_ACTIVE;

	if (rail_monitor_init() != 0) {
		LOG_WRN("Rail monitor disabled (init failed)");
		return;
	}

	LOG_INF("Rail monitor started — interval %d ms", CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS);

	while (1) {
		const bool pg1 = gpio_pin_get_dt(&vreg1_pgood) > 0;
		const bool pg2 = gpio_pin_get_dt(&vreg2_pgood) > 0;

		if (prev_pg1 && !pg1) {
			LOG_WRN("VREG_1_PGOOD lost (PC2 went low)");
			bac_fdir_send(BAC_FDIR_ERROR, BAC_FDIR_SS_EPS_RAIL, BAC_FDIR_ERR_RAIL_LOST,
				      1U);
		} else if (!prev_pg1 && pg1) {
			LOG_INF("VREG_1_PGOOD recovered");
		}
		if (prev_pg2 && !pg2) {
			LOG_WRN("VREG_2_PGOOD lost (PC1 went low)");
			bac_fdir_send(BAC_FDIR_ERROR, BAC_FDIR_SS_EPS_RAIL, BAC_FDIR_ERR_RAIL_LOST,
				      2U);
		} else if (!prev_pg2 && pg2) {
			LOG_INF("VREG_2_PGOOD recovered");
		}
		prev_pg1 = pg1;
		prev_pg2 = pg2;

		can_state_check(&prev_can_state);

		const bool ok = pg1 && pg2;
		(void)gpio_pin_set_dt(&eps_ok, ok ? 1 : 0);
		atomic_set(&led_state,
			   ok ? (atomic_val_t)BAC_EPS_LED_NOMINAL : (atomic_val_t)BAC_EPS_LED_SAFE);

		k_sleep(K_MSEC(CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS));
	}
}

void bac_eps_node_run(void)
{
	LOG_INF("EPS node starting, CSP address %d, peer %d", BAC_NODE_EPS, BAC_NODE_SBC);

	atomic_set(&led_state, (atomic_val_t)BAC_EPS_LED_INIT);

	/* LED indicator first so the user has feedback during the rest of init. */
	k_thread_create(&led_thread_data, led_stack, K_THREAD_STACK_SIZEOF(led_stack),
			led_state_task, NULL, NULL, NULL, LED_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&led_thread_data, "eps_led");

	/* CAN1 is enabled by hardware pull-down on STB and SHDN. Only CAN2
	 * needs an active drive to leave standby. */
	if (enable_can2() != 0) {
		LOG_WRN("CAN2 not available; continuing with CAN1 only");
	}

	bac_heartbeat_tx_start();
	bac_hk_server_start();
	bac_hk_publish_start();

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
