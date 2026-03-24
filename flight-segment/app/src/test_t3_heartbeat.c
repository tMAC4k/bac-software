/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t3_heartbeat.h"
#include "services/heartbeat.h"

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(test_t3, CONFIG_LOG_DEFAULT_LEVEL);

static const struct gpio_dt_spec hb_led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/* Heartbeat visual state */
static atomic_t peer_alive;         /* 1 = receiving heartbeats, 0 = peer lost */
static volatile int64_t last_rx_ts; /* timestamp of last RX heartbeat */

/* Result struct readable via debugger */
volatile struct {
	uint32_t magic; /* 0xBAC0CAFE */
	uint32_t tx_sent;
	uint32_t rx_gaps;
	uint32_t peer_lost_events;
	uint32_t passed;
} t3_result;

static atomic_t lost_events;

static void t3_rx_cb(uint32_t seq)
{
	ARG_UNUSED(seq);
	atomic_set(&peer_alive, 1);
	last_rx_ts = k_uptime_get();
}

static void t3_loss_cb(uint8_t peer_addr, uint32_t missed)
{
	LOG_WRN("T3: peer %d lost — %u consecutive misses", peer_addr, missed);
	atomic_set(&peer_alive, 0);
	atomic_inc(&lost_events);
}

/*
 * LED heartbeat visual thread:
 *
 * When peer is alive (receiving heartbeats):
 *   Double-pulse "lub-dub" pattern like a real heartbeat
 *   [ON 80ms] [OFF 80ms] [ON 80ms] [OFF 260ms] = 500ms cycle = 2 Hz
 *
 * When peer is lost (no heartbeats):
 *   LED stays OFF (flatline)
 *
 * Test by pulling the CAN cable — LED flatlines.
 * Reconnect — LED resumes beating.
 */
#define HB_LED_STACK_SIZE 512
#define HB_LED_PRIORITY   14

static void hb_led_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* Timeout: if no heartbeat received in 1500ms, peer is dead */
	const int64_t timeout_ms =
		(int64_t)CONFIG_BAC_HEARTBEAT_INTERVAL_MS * CONFIG_BAC_HEARTBEAT_MISS_THRESHOLD;

	while (1) {
		/* Check freshness of last RX timestamp */
		int64_t age = k_uptime_get() - last_rx_ts;

		if (last_rx_ts > 0 && age < timeout_ms) {
			/* Peer alive — lub-dub heartbeat pattern */
			gpio_pin_set_dt(&hb_led, 1);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&hb_led, 0);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&hb_led, 1);
			k_sleep(K_MSEC(80));
			gpio_pin_set_dt(&hb_led, 0);
			k_sleep(K_MSEC(260));
		} else {
			/* Flatline — peer dead or never seen */
			gpio_pin_set_dt(&hb_led, 0);
			k_sleep(K_MSEC(50));
		}
	}
}

static K_THREAD_STACK_DEFINE(hb_led_stack, HB_LED_STACK_SIZE);
static struct k_thread hb_led_thread;

void test_t3_run(void)
{
	LOG_INF("=== T3: Heartbeat 2 Hz (infinite, LED visual) ===");
	LOG_INF("LED: lub-dub when peer alive, flatline when lost");
	LOG_INF("Test FDIR: pull CAN cable -> flatline -> reconnect -> beats resume");

	/* Configure LED */
	if (gpio_is_ready_dt(&hb_led)) {
		gpio_pin_configure_dt(&hb_led, GPIO_OUTPUT_INACTIVE);
	}

	/* Start as not alive — LED will flatline until first heartbeat */
	atomic_set(&peer_alive, 0);
	atomic_set(&lost_events, 0);

	/* Register RX callback — marks peer alive on each heartbeat */
	bac_heartbeat_set_rx_cb(t3_rx_cb);

	/* Start heartbeat TX and RX */
	bac_heartbeat_tx_start();
	bac_heartbeat_rx_start(t3_loss_cb);

	/* Start LED visual thread */
	k_thread_create(&hb_led_thread, hb_led_stack, K_THREAD_STACK_SIZEOF(hb_led_stack),
			hb_led_task, NULL, NULL, NULL, HB_LED_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&hb_led_thread, "hb_led");

	/* Run forever, update result struct periodically */
	while (1) {
		k_sleep(K_SECONDS(5));

		t3_result.tx_sent = bac_heartbeat_get_seq();
		t3_result.rx_gaps = bac_heartbeat_get_rx_gaps();
		t3_result.peer_lost_events = (uint32_t)atomic_get(&lost_events);
		t3_result.passed = (t3_result.rx_gaps == 0) ? 1 : 0;
		t3_result.magic = 0xBAC0CAFE;

		LOG_INF("T3: TX=%u gaps=%u lost_events=%u peer=%s", t3_result.tx_sent,
			t3_result.rx_gaps, t3_result.peer_lost_events,
			atomic_get(&peer_alive) ? "ALIVE" : "LOST");
	}
}
