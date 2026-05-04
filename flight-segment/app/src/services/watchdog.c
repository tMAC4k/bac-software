/* SPDX-License-Identifier: Apache-2.0 */

#include "watchdog.h"

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(watchdog, CONFIG_LOG_DEFAULT_LEVEL);

/* cppcheck-suppress syntaxError ; DT_NODELABEL is a Zephyr build-time macro
 * (resolved by the devicetree generator), opaque to cppcheck. The Zephyr
 * compile path validates this reference during build. */
#if !DT_NODE_EXISTS(DT_NODELABEL(wdi_ext))
#error "CONFIG_BAC_WATCHDOG_EXT requires a `wdi_ext` node label in the board devicetree"
#endif

static const struct gpio_dt_spec wdi_ext = GPIO_DT_SPEC_GET(DT_NODELABEL(wdi_ext), gpios);

/* TPS3813K33 timeout is 2.5 s, edge-triggered. 1.0 s gives 1.5 s of
 * grace if a higher-priority storm briefly preempts this thread. */
#define WDI_KICK_PERIOD_MS 1000

#define WDI_THREAD_STACK_SIZE 384
/* Higher priority than HK (9) and LED (14) so a busy app cannot starve
 * the kick. Stays preemptible so it can be debugged from a shell. */
#define WDI_THREAD_PRIORITY   5

static K_THREAD_STACK_DEFINE(wdi_thread_stack, WDI_THREAD_STACK_SIZE);
static struct k_thread wdi_thread;

static void wdi_kick_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("WDI kick thread started, period=%d ms", WDI_KICK_PERIOD_MS);
	while (1) {
		int ret = gpio_pin_toggle_dt(&wdi_ext);
		if (ret != 0) {
			/* A toggle failure means the supervisor is no longer being
			 * fed; the TPS3813K33 will assert RESET within 2.5 s. Log
			 * loudly so the operator has context before the reset hits. */
			LOG_ERR("WDI_EXT toggle failed: %d (TPS3813K33 RESET in <2.5 s)", ret);
		}
		k_sleep(K_MSEC(WDI_KICK_PERIOD_MS));
	}
}

void bac_watchdog_start(void)
{
	int ret;

	if (!gpio_is_ready_dt(&wdi_ext)) {
		LOG_ERR("WDI_EXT GPIO not ready; external watchdog will not be fed");
		return;
	}

	ret = gpio_pin_configure_dt(&wdi_ext, GPIO_OUTPUT_INACTIVE);
	if (ret != 0) {
		LOG_ERR("WDI_EXT pin configure failed: %d", ret);
		return;
	}

	k_thread_create(&wdi_thread, wdi_thread_stack, K_THREAD_STACK_SIZEOF(wdi_thread_stack),
			wdi_kick_task, NULL, NULL, NULL, WDI_THREAD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&wdi_thread, "wdi_kick");
}
