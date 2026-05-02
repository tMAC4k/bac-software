/* SPDX-License-Identifier: Apache-2.0 */

#include "hk.h"
#include "heartbeat.h"

#include <math.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

#ifdef CONFIG_BAC_SENSOR_TMP1075
#include "sensors/tmp1075.h"
#endif
#ifdef CONFIG_BAC_SENSOR_INA219
#include "sensors/ina219.h"
#endif

LOG_MODULE_REGISTER(hk, CONFIG_LOG_DEFAULT_LEVEL);

#define HK_SERVER_STACK_SIZE 1536
#define HK_SERVER_PRIORITY   9

static K_THREAD_STACK_DEFINE(hk_server_stack, HK_SERVER_STACK_SIZE);
static struct k_thread hk_server_thread;

void bac_hk_fill(struct bac_hk_packet *pkt)
{
	memset(pkt, 0, sizeof(*pkt));

#ifdef CONFIG_BAC_SENSOR_TMP1075
	{
		int32_t temp_mC = 0;
		if (bac_tmp1075_read_mC(&temp_mC) == 0) {
			pkt->mcu_temp = (float)temp_mC / 1000.0f;
		} else {
			/* NaN signals an invalid reading — 0.0 C is a plausible LEO temp */
			pkt->mcu_temp = NAN;
		}
	}
#else
	pkt->mcu_temp = 25.5f;
#endif
	pkt->uptime = k_uptime_get_32() / 1000;
	pkt->node_state = BAC_STATE_NOMINAL;
	pkt->can_errors = 0;
	pkt->gnss_fix = BAC_GNSS_FIX_3D;
	pkt->gnss_lat = 51.4934; /* Mock: London */
	pkt->gnss_lon = -0.0098;
	pkt->gnss_alt = 400000.0f; /* 400 km LEO */
#ifdef CONFIG_BAC_SENSOR_INA219
	{
		struct bac_ina219_reading r;
		if (bac_ina219_read(BAC_RAIL_3V3, &r) == 0) {
			pkt->bus_voltage = (float)r.bus_mV / 1000.0f;
			pkt->bus_current = (float)r.current_mA / 1000.0f;
		} else {
			pkt->bus_voltage = 0.0f;
			pkt->bus_current = 0.0f;
		}
	}
#else
	pkt->bus_voltage = 3.3f;
	pkt->bus_current = 0.15f;
#endif
	pkt->rtc_time = 1740700000; /* Mock epoch */
	pkt->fram_usage = 128;
	pkt->imu_quat[0] = 1.0f; /* w — identity quaternion */
	pkt->imu_quat[1] = 0.0f; /* x */
	pkt->imu_quat[2] = 0.0f; /* y */
	pkt->imu_quat[3] = 0.0f; /* z */
}

static void hk_server_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *req;
	csp_packet_t *resp;

	if (csp_bind(&sock, BAC_PORT_HK) != CSP_ERR_NONE) {
		LOG_ERR("HK server: bind failed on port %d", BAC_PORT_HK);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("HK server: listen failed");
		return;
	}

	LOG_INF("HK server started on port %d", BAC_PORT_HK);

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		/* Read (and discard) the request packet */
		req = csp_read(conn, 1000);
		if (req != NULL) {
			csp_buffer_free(req);
		}

		/* Send HK response */
		resp = csp_buffer_get(sizeof(struct bac_hk_packet));
		if (resp != NULL) {
			bac_hk_fill((struct bac_hk_packet *)resp->data);
			resp->length = sizeof(struct bac_hk_packet);
			csp_send(conn, resp);
			LOG_DBG("HK response sent (%zu bytes)", sizeof(struct bac_hk_packet));
		} else {
			LOG_WRN("HK server: buffer alloc failed");
		}

		csp_close(conn);
	}
}

void bac_hk_server_start(void)
{
	k_thread_create(&hk_server_thread, hk_server_stack, K_THREAD_STACK_SIZEOF(hk_server_stack),
			hk_server_task, NULL, NULL, NULL, HK_SERVER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&hk_server_thread, "hk_server");
}

int bac_hk_request(uint8_t peer_addr, struct bac_hk_packet *out, uint32_t timeout_ms)
{
	csp_conn_t *conn;
	csp_packet_t *req;
	csp_packet_t *resp;

	conn = csp_connect(CSP_PRIO_NORM, peer_addr, BAC_PORT_HK, timeout_ms, CSP_O_NONE);
	if (conn == NULL) {
		LOG_ERR("HK request: connect to node %d failed", peer_addr);
		return -ECONNREFUSED;
	}

	/* Send empty request packet */
	req = csp_buffer_get(1);
	if (req == NULL) {
		csp_close(conn);
		return -ENOMEM;
	}
	req->data[0] = 0x01; /* HK request marker */
	req->length = 1;
	csp_send(conn, req);

	/* Wait for response */
	resp = csp_read(conn, timeout_ms);
	if (resp == NULL) {
		LOG_ERR("HK request: no response from node %d", peer_addr);
		csp_close(conn);
		return -ETIMEDOUT;
	}

	if (resp->length < sizeof(struct bac_hk_packet)) {
		LOG_ERR("HK request: short response (%u < %zu)", resp->length,
			sizeof(struct bac_hk_packet));
		csp_buffer_free(resp);
		csp_close(conn);
		return -EMSGSIZE;
	}

	memcpy(out, resp->data, sizeof(struct bac_hk_packet));
	csp_buffer_free(resp);
	csp_close(conn);

	return 0;
}
