/* SPDX-License-Identifier: Apache-2.0 */

#include "eps_node.h"

#include <zephyr/kernel.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <bac/node_ids.h>

#include "services/heartbeat.h"
#include "services/hk.h"

LOG_MODULE_REGISTER(eps_node, CONFIG_LOG_DEFAULT_LEVEL);

/*
 * Devicetree-bound GPIOs (see bac/eps_stm32f405.dts).
 *
 *   can2_stb  / can2_shdn  : TCAN334G #2 control. Both ACTIVE_LOW.
 *                            Board pulls up by default, so firmware must
 *                            drive them low to bring CAN2 out of standby.
 *   led0                   : User LED on PA15. Used as a visual state
 *                            indicator (slow blink during init, solid
 *                            when nominal).
 */
static const struct gpio_dt_spec can2_stb = GPIO_DT_SPEC_GET(DT_NODELABEL(can2_stb), gpios);
static const struct gpio_dt_spec can2_shdn = GPIO_DT_SPEC_GET(DT_NODELABEL(can2_shdn), gpios);
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/*
 * LED state, set to 1 once the node finishes init and is considered
 * nominal. Read by the LED thread; written once from the main entry.
 */
static atomic_t nominal;

#define LED_STACK_SIZE 384
#define LED_PRIORITY   14
#define LED_BLINK_MS   500

static K_THREAD_STACK_DEFINE(led_stack, LED_STACK_SIZE);
static struct k_thread led_thread_data;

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
		if (atomic_get(&nominal) != 0) {
			(void)gpio_pin_set_dt(&led, 1);
			k_sleep(K_MSEC(1000));
		} else {
			(void)gpio_pin_toggle_dt(&led);
			k_sleep(K_MSEC(LED_BLINK_MS));
		}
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

void bac_eps_node_run(void)
{
	LOG_INF("EPS node starting, CSP address %d, peer %d", BAC_NODE_EPS, BAC_NODE_SBC);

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

	atomic_set(&nominal, 1);
	LOG_INF("EPS node init complete");

	/* Services run in their own threads. Park the main thread. */
	while (1) {
		k_sleep(K_FOREVER);
	}
}
