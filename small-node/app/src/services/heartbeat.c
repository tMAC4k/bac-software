/* SPDX-License-Identifier: Apache-2.0 */

#include "heartbeat.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <csp/csp.h>

/* The EPS operating-mode getter lives in eps_node.c, which is linked only for
 * the EPS node build; other builds (the PoC/test configs) have no mode and
 * report NOMINAL. Same gating pattern as hk.c. */
#ifdef CONFIG_BAC_NODE_EPS
#include "eps_node.h"
#endif

LOG_MODULE_REGISTER(heartbeat, CONFIG_LOG_DEFAULT_LEVEL);

#define HB_TX_STACK_SIZE 1024
#define HB_TX_PRIORITY   8
#define HB_RX_STACK_SIZE 1024
#define HB_RX_PRIORITY   8

static K_THREAD_STACK_DEFINE(hb_tx_stack, HB_TX_STACK_SIZE);
static K_THREAD_STACK_DEFINE(hb_rx_stack, HB_RX_STACK_SIZE);
static struct k_thread hb_tx_thread;
static struct k_thread hb_rx_thread;

static atomic_t tx_seq;
static atomic_t rx_gap_count;
static bac_heartbeat_loss_cb_t loss_callback;
static bac_heartbeat_rx_cb_t rx_callback;

static void hb_tx_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_conn_t *conn;
	csp_packet_t *pkt;

	LOG_INF("Heartbeat TX started — interval %d ms, addr %d", CONFIG_BAC_HEARTBEAT_INTERVAL_MS,
		CONFIG_BAC_NODE_ADDRESS);

	while (1) {
		conn = csp_connect(CSP_PRIO_HIGH, CONFIG_BAC_PEER_ADDRESS, BAC_PORT_HEARTBEAT, 0,
				   CSP_O_NONE);
		if (conn == NULL) {
			LOG_WRN("HB TX: connect failed");
			k_sleep(K_MSEC(CONFIG_BAC_HEARTBEAT_INTERVAL_MS));
			continue;
		}

		pkt = csp_buffer_get(sizeof(struct bac_heartbeat_msg));
		if (pkt == NULL) {
			LOG_WRN("HB TX: buffer alloc failed");
			csp_close(conn);
			k_sleep(K_MSEC(CONFIG_BAC_HEARTBEAT_INTERVAL_MS));
			continue;
		}

		struct bac_heartbeat_msg *hb = (struct bac_heartbeat_msg *)pkt->data;
#ifdef CONFIG_BAC_NODE_EPS
		hb->node_state = (uint8_t)bac_eps_get_mode();
#else
		hb->node_state = BAC_STATE_NOMINAL;
#endif
		hb->error_count = 0;
		/* uptime_s on the wire (TN-001 §5.3.2). k_uptime_get_32() returns
		 * milliseconds and wraps at ~49.7 days; dividing by 1000U narrows
		 * to seconds within the same uint32_t domain. */
		hb->uptime_s = k_uptime_get_32() / 1000U;
		hb->seq = (uint32_t)atomic_inc(&tx_seq);

		pkt->length = sizeof(struct bac_heartbeat_msg);

		csp_send(conn, pkt);
		csp_close(conn);

		k_sleep(K_MSEC(CONFIG_BAC_HEARTBEAT_INTERVAL_MS));
	}
}

static void hb_rx_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *pkt;
	uint32_t last_seq = UINT32_MAX;
	uint32_t miss_count = 0;
	int64_t last_rx_time = k_uptime_get();
	int64_t timeout_ms =
		(int64_t)CONFIG_BAC_HEARTBEAT_INTERVAL_MS * CONFIG_BAC_HEARTBEAT_MISS_THRESHOLD;

	if (csp_bind(&sock, BAC_PORT_HEARTBEAT) != CSP_ERR_NONE) {
		LOG_ERR("HB RX: bind failed on port %d", BAC_PORT_HEARTBEAT);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("HB RX: listen failed");
		return;
	}

	LOG_INF("Heartbeat RX started — miss threshold %d (%lld ms)",
		CONFIG_BAC_HEARTBEAT_MISS_THRESHOLD, timeout_ms);

	while (1) {
		conn = csp_accept(&sock, CONFIG_BAC_HEARTBEAT_INTERVAL_MS);
		if (conn == NULL) {
			/* Timeout — check if we've lost the peer */
			int64_t elapsed = k_uptime_get() - last_rx_time;

			if (elapsed > timeout_ms) {
				miss_count++;
				LOG_WRN("HB RX: peer lost — %lld ms "
					"since last HB (miss #%u)",
					elapsed, miss_count);
				if (loss_callback) {
					loss_callback(CONFIG_BAC_PEER_ADDRESS, miss_count);
				}
			}
			continue;
		}

		pkt = csp_read(conn, 100);
		if (pkt != NULL) {
			if (pkt->length < sizeof(struct bac_heartbeat_msg)) {
				LOG_WRN("HB RX: short packet (%u < %zu)", pkt->length,
					sizeof(struct bac_heartbeat_msg));
				csp_buffer_free(pkt);
				csp_close(conn);
				continue;
			}

			struct bac_heartbeat_msg *hb = (struct bac_heartbeat_msg *)pkt->data;

			/* Detect peer restart (seq wrapped far backwards) */
			if (last_seq != UINT32_MAX && hb->seq < last_seq &&
			    (last_seq - hb->seq) > (UINT32_MAX / 2)) {
				LOG_WRN("HB RX: peer restart detected "
					"(seq %u -> %u)",
					last_seq, hb->seq);
			} else if (last_seq != UINT32_MAX && hb->seq != last_seq + 1) {
				uint32_t gap = hb->seq - last_seq - 1;

				atomic_add(&rx_gap_count, gap);
				LOG_WRN("HB RX: gap detected — expected "
					"seq %u, got %u (%u missed)",
					last_seq + 1, hb->seq, gap);
			}

			last_seq = hb->seq;
			last_rx_time = k_uptime_get();
			miss_count = 0;

			if (rx_callback) {
				rx_callback(hb->seq);
			}

			LOG_DBG("HB RX: seq=%u state=%u uptime=%u s", hb->seq, hb->node_state,
				hb->uptime_s);

			csp_buffer_free(pkt);
		}

		csp_close(conn);
	}
}

void bac_heartbeat_tx_start(void)
{
	atomic_set(&tx_seq, 0);

	k_thread_create(&hb_tx_thread, hb_tx_stack, K_THREAD_STACK_SIZEOF(hb_tx_stack), hb_tx_task,
			NULL, NULL, NULL, HB_TX_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&hb_tx_thread, "hb_tx");
}

void bac_heartbeat_rx_start(bac_heartbeat_loss_cb_t loss_cb)
{
	atomic_set(&rx_gap_count, 0);
	loss_callback = loss_cb;

	k_thread_create(&hb_rx_thread, hb_rx_stack, K_THREAD_STACK_SIZEOF(hb_rx_stack), hb_rx_task,
			NULL, NULL, NULL, HB_RX_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&hb_rx_thread, "hb_rx");
}

uint32_t bac_heartbeat_get_seq(void)
{
	return (uint32_t)atomic_get(&tx_seq);
}

uint32_t bac_heartbeat_get_rx_gaps(void)
{
	return (uint32_t)atomic_get(&rx_gap_count);
}

void bac_heartbeat_set_rx_cb(bac_heartbeat_rx_cb_t cb)
{
	rx_callback = cb;
}
