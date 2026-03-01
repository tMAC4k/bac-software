/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t3_heartbeat.h"
#include "services/heartbeat.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(test_t3, CONFIG_LOG_DEFAULT_LEVEL);

#define T3_DURATION_MIN    10
#define T3_REPORT_INTERVAL K_SECONDS(60)

static void t3_loss_cb(uint8_t peer_addr, uint32_t missed)
{
	LOG_WRN("T3: peer %d lost — %u consecutive misses", peer_addr,
		missed);
}

void test_t3_run(void)
{
	int64_t start_time;
	int64_t elapsed_min;
	uint32_t gaps;

	LOG_INF("=== T3: Heartbeat 2 Hz / %d min Test ===", T3_DURATION_MIN);

	/* Both nodes TX and RX simultaneously */
	bac_heartbeat_tx_start();
	bac_heartbeat_rx_start(t3_loss_cb);

	start_time = k_uptime_get();

	for (int min = 1; min <= T3_DURATION_MIN; min++) {
		k_sleep(T3_REPORT_INTERVAL);

		elapsed_min = (k_uptime_get() - start_time) / 60000;
		gaps = bac_heartbeat_get_rx_gaps();

		LOG_INF("T3 Report [%lld min]: TX seq=%u, RX gaps=%u",
			elapsed_min, bac_heartbeat_get_seq(), gaps);
	}

	/* Final report */
	gaps = bac_heartbeat_get_rx_gaps();

	LOG_INF("=== T3 Results ===");
	LOG_INF("Duration: %d minutes", T3_DURATION_MIN);
	LOG_INF("TX heartbeats sent: %u", bac_heartbeat_get_seq());
	LOG_INF("RX gaps detected: %u", gaps);

	if (gaps == 0) {
		LOG_INF("T3 PASS");
	} else {
		LOG_ERR("T3 FAIL: %u heartbeat gaps detected", gaps);
	}
}
