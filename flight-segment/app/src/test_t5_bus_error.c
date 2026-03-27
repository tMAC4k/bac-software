/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t5_bus_error.h"
#include "services/heartbeat.h"
#include "services/hk.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(test_t5, CONFIG_LOG_DEFAULT_LEVEL);

#define T5_POLL_INTERVAL K_MSEC(200)

static const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));
static const struct gpio_dt_spec t5_led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/*
 * CAN bus state, shared with LED thread:
 * 0 = ERROR_ACTIVE (healthy)
 * 1 = ERROR_WARNING / ERROR_PASSIVE
 * 2 = BUS_OFF (dead)
 */
static atomic_t bus_state;
static atomic_t peer_alive;
static atomic_t recovery_count;

/* Result struct readable via debugger */
volatile struct {
	uint32_t magic;
	uint32_t recoveries;
	uint32_t hb_gaps;
	uint32_t can_state;
	uint32_t passed;
} t5_result;

static void t5_loss_cb(uint8_t peer_addr, uint32_t missed)
{
	ARG_UNUSED(peer_addr);
	ARG_UNUSED(missed);
	atomic_set(&peer_alive, 0);
}

static void t5_rx_cb(uint32_t seq)
{
	ARG_UNUSED(seq);
	atomic_set(&peer_alive, 1);
}

/*
 * LED visual thread:
 *
 * HEALTHY (bus OK + peer alive):  lub-dub heartbeat pattern
 * WARNING (bus error):            fast frantic blink (SOS)
 * BUS_OFF:                        LED off (dead)
 * RECOVERY (just recovered):      3 slow celebratory flashes
 */
#define T5_LED_STACK 512
static K_THREAD_STACK_DEFINE(t5_led_stack, T5_LED_STACK);
static struct k_thread t5_led_thread;

static void t5_led_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	uint32_t prev_state = 99; /* force first transition */

	while (1) {
		uint32_t st = (uint32_t)atomic_get(&bus_state);
		bool alive = atomic_get(&peer_alive);

		/* Detect recovery transition */
		if (prev_state >= 1 && st == 0 && alive) {
			/* Just recovered! Celebration: 3 long flashes */
			for (int i = 0; i < 3; i++) {
				gpio_pin_set_dt(&t5_led, 1);
				k_sleep(K_MSEC(300));
				gpio_pin_set_dt(&t5_led, 0);
				k_sleep(K_MSEC(200));
			}
			prev_state = st;
			continue;
		}
		prev_state = st;

		if (st == 2) {
			/* BUS_OFF — dead, LED off */
			gpio_pin_set_dt(&t5_led, 0);
			k_sleep(K_MSEC(100));
		} else if (st == 1 || !alive) {
			/* WARNING or peer lost — frantic fast blink */
			gpio_pin_set_dt(&t5_led, 1);
			k_sleep(K_MSEC(50));
			gpio_pin_set_dt(&t5_led, 0);
			k_sleep(K_MSEC(50));
		} else {
			/* HEALTHY — lub-dub heartbeat */
			gpio_pin_set_dt(&t5_led, 1);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&t5_led, 0);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&t5_led, 1);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&t5_led, 0);
			k_sleep(K_MSEC(260));
		}
	}
}

static void t5_monitor(void)
{
	enum can_state state;
	struct can_bus_err_cnt err_cnt;
	bool was_error = false;
	uint32_t report_num = 0;

	atomic_set(&bus_state, 0);
	atomic_set(&peer_alive, 0);
	atomic_set(&recovery_count, 0);

	LOG_INF("T5: monitoring CAN bus (infinite)");
	LOG_INF("LED: lub-dub=healthy, fast blink=error, off=bus-off");
	LOG_INF("Disconnect CAN cable to test! Reconnect to see recovery.");

	while (1) {
		can_get_state(can_dev, &state, &err_cnt);

		if (state == CAN_STATE_BUS_OFF) {
			atomic_set(&bus_state, 2);
			was_error = true;

			int ret = can_recover(can_dev, K_SECONDS(2));
			LOG_WRN("T5: BUS_OFF — recovery %s (TX_ERR=%u RX_ERR=%u)",
				ret == 0 ? "OK" : "FAIL", err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
		} else if (state != CAN_STATE_ERROR_ACTIVE) {
			atomic_set(&bus_state, 1);
			was_error = true;
		} else {
			if (was_error) {
				atomic_inc(&recovery_count);
				LOG_INF("T5: bus RECOVERED (#%u)",
					(uint32_t)atomic_get(&recovery_count));
				was_error = false;
			}
			atomic_set(&bus_state, 0);
		}

		report_num++;
		if ((report_num % 50) == 0) {
			uint32_t gaps = bac_heartbeat_get_rx_gaps();

			LOG_INF("T5: CAN=%s TX_ERR=%u RX_ERR=%u HB_gaps=%u recoveries=%u peer=%s",
				state == CAN_STATE_ERROR_ACTIVE ? "OK" : "ERR", err_cnt.tx_err_cnt,
				err_cnt.rx_err_cnt, gaps, (uint32_t)atomic_get(&recovery_count),
				atomic_get(&peer_alive) ? "ALIVE" : "LOST");

			t5_result.recoveries = (uint32_t)atomic_get(&recovery_count);
			t5_result.hb_gaps = gaps;
			t5_result.can_state = (uint32_t)state;
			t5_result.passed = (state == CAN_STATE_ERROR_ACTIVE) ? 1 : 0;
			t5_result.magic = 0xBAC0CAFE;
		}

		k_sleep(T5_POLL_INTERVAL);
	}
}

void test_t5_run(void)
{
	LOG_INF("=== T5: Bus Error Recovery (infinite, LED visual) ===");

	if (gpio_is_ready_dt(&t5_led)) {
		gpio_pin_configure_dt(&t5_led, GPIO_OUTPUT_INACTIVE);
	}

	/* Register heartbeat RX callback */
	bac_heartbeat_set_rx_cb(t5_rx_cb);

	/* Start background services */
	bac_heartbeat_tx_start();
	bac_heartbeat_rx_start(t5_loss_cb);

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		bac_hk_server_start();
	}

	/* Start LED visual thread */
	k_thread_create(&t5_led_thread, t5_led_stack, K_THREAD_STACK_SIZEOF(t5_led_stack),
			t5_led_task, NULL, NULL, NULL, 14, 0, K_NO_WAIT);
	k_thread_name_set(&t5_led_thread, "t5_led");

	/* Monitor forever */
	t5_monitor();
}
