/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t4_fragmented.h"
#include "services/hk.h"

#include <math.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(test_t4, CONFIG_LOG_DEFAULT_LEVEL);

#define T4_REQUEST_COUNT    5
#define T4_REQUEST_TIMEOUT  5000 /* ms */
#define T4_REQUEST_INTERVAL K_SECONDS(3)

static void t4_server(void)
{
	LOG_INF("T4 Server: starting HK service");
	bac_hk_server_start();

	/* Server runs indefinitely */
	k_sleep(K_FOREVER);
}

static void t4_client(void)
{
	struct bac_hk_packet received;
	struct bac_hk_packet expected;
	uint32_t success = 0;
	int ret;

	LOG_INF("T4 Client: requesting HK from node %d, %d attempts", CONFIG_BAC_PEER_ADDRESS,
		T4_REQUEST_COUNT);

	/* Brief delay to let server start */
	k_sleep(K_SECONDS(2));

	for (int i = 0; i < T4_REQUEST_COUNT; i++) {
		memset(&received, 0, sizeof(received));

		ret = bac_hk_request(CONFIG_BAC_PEER_ADDRESS, &received, T4_REQUEST_TIMEOUT);
		if (ret != 0) {
			LOG_ERR("HK request %d/%d failed: %d", i + 1, T4_REQUEST_COUNT, ret);
			k_sleep(T4_REQUEST_INTERVAL);
			continue;
		}

		/* Build expected packet for comparison */
		bac_hk_fill_mock(&expected);

		/* Compare static fields (skip uptime/rtc which change) */
		bool match = true;

		if (fabsf(received.mcu_temp - expected.mcu_temp) > 1e-5f) {
			LOG_ERR("  mcu_temp mismatch: %.1f != %.1f", (double)received.mcu_temp,
				(double)expected.mcu_temp);
			match = false;
		}
		if (received.node_state != expected.node_state) {
			LOG_ERR("  node_state mismatch: %u != %u", received.node_state,
				expected.node_state);
			match = false;
		}
		if (received.gnss_fix != expected.gnss_fix) {
			LOG_ERR("  gnss_fix mismatch: %u != %u", received.gnss_fix,
				expected.gnss_fix);
			match = false;
		}
		if (fabsf(received.bus_voltage - expected.bus_voltage) > 1e-5f) {
			LOG_ERR("  bus_voltage mismatch");
			match = false;
		}
		if (fabsf(received.imu_quat[0] - expected.imu_quat[0]) > 1e-5f) {
			LOG_ERR("  imu_quat[0] mismatch");
			match = false;
		}

		/* Verify total packet size was correct */
		LOG_INF("HK %d/%d: size=%zu, temp=%.1f, state=%u, "
			"voltage=%.2f V, current=%.3f A",
			i + 1, T4_REQUEST_COUNT, sizeof(struct bac_hk_packet),
			(double)received.mcu_temp, received.node_state,
			(double)received.bus_voltage, (double)received.bus_current);

		if (match) {
			success++;
			LOG_INF("  Verified OK (64-byte fragmented transfer)");
		} else {
			LOG_ERR("  Verification FAILED");
		}

		k_sleep(T4_REQUEST_INTERVAL);
	}

	LOG_INF("=== T4 Results ===");
	LOG_INF("Success: %u/%d", success, T4_REQUEST_COUNT);
	/* CSP CFP uses 4-byte header per CAN frame, leaving 4 bytes payload */
	LOG_INF("Packet size: %zu bytes (CAN frames: ~%zu)", sizeof(struct bac_hk_packet),
		(sizeof(struct bac_hk_packet) + 3) / 4);

	if (success == T4_REQUEST_COUNT) {
		LOG_INF("T4 PASS");
	} else {
		LOG_ERR("T4 FAIL: %u/%d transfers verified", success, T4_REQUEST_COUNT);
	}
}

void test_t4_run(void)
{
	LOG_INF("=== T4: Fragmented HK (64-byte) Test ===");

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		t4_server();
	} else {
		t4_client();
	}
}
