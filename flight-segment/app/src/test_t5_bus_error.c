/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t5_bus_error.h"
#include "services/heartbeat.h"
#include "services/hk.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(test_t5, CONFIG_LOG_DEFAULT_LEVEL);

#define T5_DURATION        K_MINUTES(5)
#define T5_REPORT_INTERVAL K_SECONDS(10)
#define T5_HK_INTERVAL     K_SECONDS(5)

static const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

static atomic_t bus_recovered;

static void t5_loss_cb(uint8_t peer_addr, uint32_t missed)
{
	LOG_WRN("T5: peer %d lost — miss #%u", peer_addr, missed);
	atomic_set(&bus_recovered, 0);
}

static const char *can_state_str(enum can_state state)
{
	switch (state) {
	case CAN_STATE_ERROR_ACTIVE:
		return "ERROR_ACTIVE";
	case CAN_STATE_ERROR_WARNING:
		return "ERROR_WARNING";
	case CAN_STATE_ERROR_PASSIVE:
		return "ERROR_PASSIVE";
	case CAN_STATE_BUS_OFF:
		return "BUS_OFF";
	case CAN_STATE_STOPPED:
		return "STOPPED";
	default:
		return "UNKNOWN";
	}
}

static void t5_monitor(void)
{
	enum can_state state;
	struct can_bus_err_cnt err_cnt;
	int64_t start = k_uptime_get();
	int64_t end = start + k_ticks_to_ms_floor64(T5_DURATION.ticks);
	uint32_t report_num = 0;
	uint32_t recovery_count = 0;
	bool was_disconnected = false;

	atomic_set(&bus_recovered, 1);

	LOG_INF("T5: monitoring CAN bus for 5 minutes");
	LOG_INF("T5: disconnect/reconnect the CAN bus during this test");

	while (k_uptime_get() < end) {
		can_get_state(can_dev, &state, &err_cnt);

		if (state != CAN_STATE_ERROR_ACTIVE) {
			was_disconnected = true;
			LOG_WRN("T5: CAN state=%s TX_ERR=%u RX_ERR=%u", can_state_str(state),
				err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);

			if (state == CAN_STATE_BUS_OFF) {
				int ret = can_recover(can_dev, K_SECONDS(2));

				LOG_WRN("T5: BUS_OFF — recovery %s",
					ret == 0 ? "succeeded" : "failed");
			}
		} else if (was_disconnected) {
			recovery_count++;
			was_disconnected = false;
			atomic_set(&bus_recovered, 1);
			LOG_INF("T5: bus RECOVERED (recovery #%u)", recovery_count);
		}

		report_num++;
		if (report_num % 10 == 0) {
			LOG_INF("T5 Status: state=%s, HB gaps=%u, "
				"TX_ERR=%u, RX_ERR=%u",
				can_state_str(state), bac_heartbeat_get_rx_gaps(),
				err_cnt.tx_err_cnt, err_cnt.rx_err_cnt);
		}

		k_sleep(T5_REPORT_INTERVAL);
	}

	LOG_INF("=== T5 Results ===");
	LOG_INF("Bus recoveries: %u", recovery_count);
	LOG_INF("Heartbeat gaps: %u", bac_heartbeat_get_rx_gaps());

	if (atomic_get(&bus_recovered)) {
		LOG_INF("T5 PASS: communication active at end of test");
	} else {
		LOG_ERR("T5 FAIL: communication not recovered");
	}
}

void test_t5_run(void)
{
	LOG_INF("=== T5: Bus Error Recovery Test ===");

	/* Start background services */
	bac_heartbeat_tx_start();
	bac_heartbeat_rx_start(t5_loss_cb);

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		bac_hk_server_start();
	}

	/* Both nodes monitor bus state */
	t5_monitor();
}
