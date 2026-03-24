/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t1_can_raw.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

LOG_MODULE_REGISTER(test_t1, CONFIG_LOG_DEFAULT_LEVEL);

#define T1_CAN_ID      0x100
#define T1_FRAME_COUNT 100
#define T1_TX_INTERVAL K_MSEC(100)
#define T1_RX_TIMEOUT  K_SECONDS(15)

/* Result struct readable via debugger (fixed address via volatile) */
volatile struct {
	uint32_t magic; /* 0xBAC0CAFE when test done */
	uint32_t tx_sent;
	uint32_t tx_errors;
	uint32_t rx_received;
	uint32_t passed; /* 1 = pass, 0 = fail */
} t1_result;

static const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

static atomic_t rx_count;
static struct k_sem rx_done;

static void t1_rx_callback(const struct device *dev, struct can_frame *frame, void *user_data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(user_data);

	uint8_t seq = frame->data[0];
	atomic_val_t count = atomic_inc(&rx_count) + 1;

	LOG_DBG("RX frame seq=%u (total %ld)", seq, count);

	if (count >= T1_FRAME_COUNT) {
		k_sem_give(&rx_done);
	}
}

static void t1_server(void)
{
	struct can_filter filter = {
		.flags = 0,
		.id = T1_CAN_ID,
		.mask = CAN_STD_ID_MASK,
	};
	int filter_id;

	LOG_INF("T1 Server: waiting for %d frames on CAN ID 0x%03X", T1_FRAME_COUNT, T1_CAN_ID);

	k_sem_init(&rx_done, 0, 1);
	atomic_set(&rx_count, 0);

	filter_id = can_add_rx_filter(can_dev, t1_rx_callback, NULL, &filter);
	if (filter_id < 0) {
		LOG_ERR("Failed to add RX filter: %d", filter_id);
		return;
	}

	if (k_sem_take(&rx_done, T1_RX_TIMEOUT) == 0) {
		LOG_INF("T1 PASS: received %ld/%d frames", atomic_get(&rx_count), T1_FRAME_COUNT);
		t1_result.passed = 1;
	} else {
		LOG_ERR("T1 FAIL: received %ld/%d frames (timeout)", atomic_get(&rx_count),
			T1_FRAME_COUNT);
		t1_result.passed = 0;
	}
	t1_result.rx_received = (uint32_t)atomic_get(&rx_count);
	t1_result.magic = 0xBAC0CAFE;

	can_remove_rx_filter(can_dev, filter_id);
}

static void t1_client(void)
{
	struct can_frame frame = {
		.flags = 0,
		.id = T1_CAN_ID,
		.dlc = 4,
	};
	int ret;
	uint32_t err_count = 0;

	LOG_INF("T1 Client: sending %d frames on CAN ID 0x%03X", T1_FRAME_COUNT, T1_CAN_ID);

	/* Brief delay to let server set up RX filter */
	k_sleep(K_SECONDS(1));

	for (int i = 0; i < T1_FRAME_COUNT; i++) {
		frame.data[0] = (uint8_t)i;
		frame.data[1] = (uint8_t)(i >> 8);
		frame.data[2] = 0xBA;
		frame.data[3] = 0xC0;

		ret = can_send(can_dev, &frame, K_SECONDS(1), NULL, NULL);
		if (ret != 0) {
			LOG_WRN("TX frame %u failed: %d", i, ret);
			err_count++;
		}

		k_sleep(T1_TX_INTERVAL);
	}

	LOG_INF("T1 Client: sent %d frames, %u errors", T1_FRAME_COUNT, err_count);

	t1_result.tx_sent = T1_FRAME_COUNT;
	t1_result.tx_errors = err_count;
	t1_result.passed = (err_count == 0) ? 1 : 0;
	t1_result.magic = 0xBAC0CAFE;

	if (err_count == 0) {
		LOG_INF("T1 Client: PASS — all frames sent");
	} else {
		LOG_ERR("T1 Client: FAIL — %u TX errors", err_count);
	}
}

void test_t1_run(void)
{
	int ret;

	if (!device_is_ready(can_dev)) {
		LOG_ERR("CAN device not ready");
		return;
	}

	ret = can_start(can_dev);
	if (ret != 0 && ret != -EALREADY) {
		LOG_ERR("Failed to start CAN: %d", ret);
		return;
	}

	LOG_INF("=== T1: Raw CAN TX/RX Test ===");

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		t1_server();
	} else {
		t1_client();
	}
}
