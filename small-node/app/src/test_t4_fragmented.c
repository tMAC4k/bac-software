/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t4_fragmented.h"
#include "services/hk.h"

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(test_t4, CONFIG_LOG_DEFAULT_LEVEL);

#define T4_REQUEST_TIMEOUT  5000 /* ms */
#define T4_REQUEST_INTERVAL K_SECONDS(2)

static const struct gpio_dt_spec t4_led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/* Result struct readable via debugger */
volatile struct {
	uint32_t magic;
	uint32_t requests;
	uint32_t success;
	uint32_t fail;
	uint32_t passed;
} t4_result;

/*
 * LED rising wave: blinks accelerate to show fragments arriving,
 * then a clean OFF gap before next cycle.
 *
 * Pattern: slow blink → faster → fastest → OFF
 * Visually looks like data "filling up".
 */
static void led_wave(void)
{
	/* 9 blinks, each faster than the last */
	const uint32_t delays[] = {120, 100, 80, 60, 50, 40, 30, 20, 15};

	for (int i = 0; i < 9; i++) {
		gpio_pin_set_dt(&t4_led, 1);
		k_sleep(K_MSEC(delays[i]));
		gpio_pin_set_dt(&t4_led, 0);
		k_sleep(K_MSEC(delays[i]));
	}
}

static void t4_server(void)
{
	LOG_INF("T4 Server: HK service — LED bursts on each 64-byte response");
	bac_hk_server_start();

	/* Server LED: OFF while idle, brief flash when client requests arrive.
	 * Since HK server runs in its own thread, we just keep LED off here.
	 * The server thread doesn't have LED access, so we do a slow "alive" blink.
	 */
	while (1) {
		/* Dim slow pulse — server alive and waiting */
		gpio_pin_set_dt(&t4_led, 1);
		k_sleep(K_MSEC(50));
		gpio_pin_set_dt(&t4_led, 0);
		k_sleep(K_MSEC(2950));
	}
}

static void t4_client(void)
{
	struct bac_mcu_hk_pkt received;
	struct bac_mcu_hk_pkt expected;
	uint32_t round = 0;
	uint32_t success = 0;
	uint32_t fail = 0;
	int ret;

	LOG_INF("T4 Client: requesting 64-byte HK from node %d (infinite)",
		CONFIG_BAC_PEER_ADDRESS);
	LOG_INF("LED: burst of 9 blinks = 9 CAN fragments received OK");

	k_sleep(K_SECONDS(2));

	while (1) {
		round++;
		memset(&received, 0, sizeof(received));

		ret = bac_hk_request(CONFIG_BAC_PEER_ADDRESS, &received, T4_REQUEST_TIMEOUT);
		if (ret != 0) {
			fail++;
			LOG_ERR("HK request %u failed: %d", round, ret);
			/* Error: triple long blink */
			for (int b = 0; b < 3; b++) {
				gpio_pin_set_dt(&t4_led, 1);
				k_sleep(K_MSEC(200));
				gpio_pin_set_dt(&t4_led, 0);
				k_sleep(K_MSEC(200));
			}
			goto update;
		}

		/* Verify packet. All fields are integer fixed-point now, so equality
		 * is exact. uptime_s drifts between server fill and client compare,
		 * so it's intentionally excluded from the match. */
		bac_hk_fill(&expected);

		bool match = (received.mcu_temp_mC == expected.mcu_temp_mC) &&
			     (received.node_state == expected.node_state) &&
			     (received.gnss_fix == expected.gnss_fix) &&
			     (received.vbus_mV == expected.vbus_mV) &&
			     (received.imu_quat_w == expected.imu_quat_w);

		if (match) {
			success++;
			/* Success: accelerating wave (slow→fast = fragments filling up) */
			led_wave();
		} else {
			fail++;
			LOG_ERR("HK request %u: verification FAILED", round);
		}

		if ((round % 5) == 0) {
			LOG_INF("T4: round=%u ok=%u fail=%u temp_mC=%d vbus_mV=%u", round, success,
				fail, received.mcu_temp_mC, received.vbus_mV);
		}

	update:
		t4_result.requests = round;
		t4_result.success = success;
		t4_result.fail = fail;
		t4_result.passed = (fail == 0) ? 1 : 0;
		t4_result.magic = 0xBAC0CAFE;

		k_sleep(T4_REQUEST_INTERVAL);
	}
}

void test_t4_run(void)
{
	LOG_INF("=== T4: Fragmented HK 64-byte (infinite, LED visual) ===");

	if (gpio_is_ready_dt(&t4_led)) {
		gpio_pin_configure_dt(&t4_led, GPIO_OUTPUT_INACTIVE);
	}

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		t4_server();
	} else {
		t4_client();
	}
}
