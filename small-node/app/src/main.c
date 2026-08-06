/* SPDX-License-Identifier: Apache-2.0
 *
 * BAC CubeSat PoC — Main entry point
 *
 * Dispatches to the selected test based on Kconfig BAC_TEST_MODE.
 * T1 uses raw Zephyr CAN API; T2-T5 initialize CSP first.
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#ifdef CONFIG_LIBCSP
#include "csp_setup.h"
#endif

/* Watchdog header resolves to a no-op static inline when the Kconfig
 * symbol is off, so no #ifdef guard around the include or the call.
 * Same pattern for the ADS1115 sensor wrapper. */
#include "services/watchdog.h"
#include "sensors/ads1115.h"

#ifdef CONFIG_BAC_TEST_T1
#include "test_t1_can_raw.h"
#endif
#ifdef CONFIG_BAC_TEST_T2
#include "test_t2_csp_ping.h"
#endif
#ifdef CONFIG_BAC_TEST_T3
#include "test_t3_heartbeat.h"
#endif
#ifdef CONFIG_BAC_TEST_T4
#include "test_t4_fragmented.h"
#endif
#ifdef CONFIG_BAC_TEST_T5
#include "test_t5_bus_error.h"
#endif
#ifdef CONFIG_BAC_TEST_T6
#include "test_t6_failover.h"
#endif
#ifdef CONFIG_BAC_NODE_EPS
#include "eps_node.h"
#endif
#ifdef CONFIG_ROCI_NODE_MCU1
#include "mcu1_node.h"
#endif
#ifdef CONFIG_ROCI_NODE_MCU2
#include "mcu2_node.h"
#endif

LOG_MODULE_REGISTER(main, CONFIG_LOG_DEFAULT_LEVEL);

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

static void led_blink_entry(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* T2+ tests and the EPS node app control LED directly — don't touch it here */
	if (IS_ENABLED(CONFIG_BAC_TEST_T2) || IS_ENABLED(CONFIG_BAC_TEST_T3) ||
	    IS_ENABLED(CONFIG_BAC_TEST_T4) || IS_ENABLED(CONFIG_BAC_TEST_T5) ||
	    IS_ENABLED(CONFIG_BAC_NODE_EPS)) {
		return;
	}

	if (!gpio_is_ready_dt(&led)) {
		return;
	}

	if (gpio_pin_configure_dt(&led, GPIO_OUTPUT_ACTIVE) != 0) {
		return;
	}

	/* Server (node_a) = 1000 ms slow blink, Client (node_b) = 250 ms fast blink */
	uint32_t interval = IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER) ? 1000 : 250;

	while (1) {
		(void)gpio_pin_toggle_dt(&led);
		k_sleep(K_MSEC(interval));
	}
}

K_THREAD_DEFINE(led_blink_tid, 512, led_blink_entry, NULL, NULL, NULL, 14, 0, 0);

int main(void)
{
	LOG_INF("========================================");
	LOG_INF("BAC CubeSat PoC");
	LOG_INF("Node address: %d", CONFIG_BAC_NODE_ADDRESS);
	LOG_INF("Peer address: %d", CONFIG_BAC_PEER_ADDRESS);
	LOG_INF("Role: %s", IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER) ? "SERVER" : "CLIENT");
	LOG_INF("========================================");

	/* External watchdog kick must start before any long-running init so
	 * the first WDI edge lands inside the TPS3813K33 2.5 s timeout.
	 * Resolves to a no-op when CONFIG_BAC_WATCHDOG_EXT is disabled. */
	bac_watchdog_start();

	/* ADS1115 channel setup (all four single-ended AINs). Resolves to
	 * a no-op returning 0 when CONFIG_BAC_SENSOR_ADS1115 is disabled. */
	{
		int adc_ret = bac_ads1115_init();
		/* cppcheck-suppress knownConditionTrueFalse ; the disabled-Kconfig
		 * stub makes this trivially false, but under the enabled build the
		 * function can fail and the warning is meaningful. */
		if (adc_ret != 0) {
			LOG_WRN("ADS1115 init failed: %d (raw reads will fail)", adc_ret);
		}
	}

	/* LED blink thread started automatically by K_THREAD_DEFINE */

	/* T1 uses raw CAN — no CSP init needed */
#if defined(CONFIG_LIBCSP) && !defined(CONFIG_BAC_TEST_T1)
	int ret = bac_csp_init();
	if (ret != 0) {
		LOG_ERR("CSP init failed: %d — aborting", ret);
		return ret;
	}
#endif

	/* Dispatch to selected runtime mode */
#ifdef CONFIG_BAC_TEST_T1
	test_t1_run();
#elif defined(CONFIG_BAC_TEST_T2)
	test_t2_run();
#elif defined(CONFIG_BAC_TEST_T3)
	test_t3_run();
#elif defined(CONFIG_BAC_TEST_T4)
	test_t4_run();
#elif defined(CONFIG_BAC_TEST_T5)
	test_t5_run();
#elif defined(CONFIG_BAC_TEST_T6)
	test_t6_run();
#elif defined(CONFIG_BAC_NODE_EPS)
	bac_eps_node_run();
#elif defined(CONFIG_ROCI_NODE_MCU1)
	roci_mcu1_node_run();
#elif defined(CONFIG_ROCI_NODE_MCU2)
	roci_mcu2_node_run();
#else
	LOG_WRN("No runtime mode selected — enable a BAC test or Roci node application");
#endif

	return 0;
}
