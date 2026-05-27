/* SPDX-License-Identifier: Apache-2.0 */

#include "hk.h"
#include "heartbeat.h"

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

/* The sensor headers expose static-inline no-op stubs returning -ENODEV
 * when their respective CONFIG_BAC_SENSOR_* symbols are disabled, so no
 * `#ifdef` guard is needed around these includes. The -ENODEV branch
 * below drives the placeholder fallback. */
#include "sensors/tmp1075.h"
#include "sensors/ina219.h"

LOG_MODULE_REGISTER(hk, CONFIG_LOG_DEFAULT_LEVEL);

#define HK_SERVER_STACK_SIZE 1536
#define HK_SERVER_PRIORITY   9

static K_THREAD_STACK_DEFINE(hk_server_stack, HK_SERVER_STACK_SIZE);
static struct k_thread hk_server_thread;

/* Q14 fixed-point: 1.0 == (1 << 14) == 16384. */
#define BAC_Q14_ONE 16384

/* Mock GNSS / RTC values used until the respective drivers land.
 * GNSS fields are integer fixed-point in udeg / mm per msg_defs.h. */
#define MOCK_GNSS_LAT_UDEG 51493400  /* 51.4934° N */
#define MOCK_GNSS_LON_UDEG (-9800)   /* 0.0098° W   */
#define MOCK_GNSS_ALT_MM   400000000 /* 400 km LEO  */
#define MOCK_RTC_EPOCH     1740700000U

void bac_hk_fill(struct bac_mcu_hk_pkt *pkt)
{
	if (pkt == NULL) {
		LOG_ERR("bac_hk_fill called with NULL pkt");
		return;
	}

	memset(pkt, 0, sizeof(*pkt));

	pkt->uptime_s = k_uptime_get_32() / 1000U;
	pkt->rtc_epoch = MOCK_RTC_EPOCH;
	pkt->node_state = BAC_STATE_NOMINAL;
	pkt->gnss_fix = BAC_GNSS_FIX_3D;
	pkt->gnss_lat_udeg = MOCK_GNSS_LAT_UDEG;
	pkt->gnss_lon_udeg = MOCK_GNSS_LON_UDEG;
	pkt->gnss_alt_mm = MOCK_GNSS_ALT_MM;
	pkt->imu_quat_w = BAC_Q14_ONE; /* identity quaternion */
	pkt->fram_usage = 128;

	{
		int32_t temp_mC = 0;
		int ret = bac_tmp1075_read_mC(&temp_mC);
		if (ret == 0) {
			if (temp_mC > INT16_MAX) {
				temp_mC = INT16_MAX;
			} else if (temp_mC < INT16_MIN) {
				temp_mC = INT16_MIN;
			}
			pkt->mcu_temp_mC = (int16_t)temp_mC;
		} else if (ret == -ENODEV) {
			/* Disabled stub (or device not ready): use placeholder so
			 * the field is visibly synthetic rather than zero. */
			pkt->mcu_temp_mC = 25500; /* 25.5 °C placeholder */
		} else {
			LOG_WRN("TMP1075 read failed (ret=%d); mcu_temp_mC stale "
				"(in-band stale flag pending #27)",
				ret);
		}
	}

	{
		struct bac_ina219_reading r;
		int ret = bac_ina219_read(BAC_INA219_RAIL_3V3, &r);
		if (ret == 0) {
			pkt->vbus_mV = r.bus_mV;
			pkt->ibus_mA = r.current_mA;
			pkt->power_mW = r.power_mW;
		} else if (ret == -ENODEV) {
			pkt->vbus_mV = 3300; /* 3.3 V placeholder  */
			pkt->ibus_mA = 150;  /* 150 mA placeholder */
			pkt->power_mW = 495; /* 3.3 V × 150 mA     */
		} else {
			LOG_WRN("INA219 3V3 read failed (ret=%d); vbus/ibus/power stale "
				"(in-band stale flag pending #27)",
				ret);
		}
	}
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
		resp = csp_buffer_get(sizeof(struct bac_mcu_hk_pkt));
		if (resp != NULL) {
			bac_hk_fill((struct bac_mcu_hk_pkt *)resp->data);
			resp->length = sizeof(struct bac_mcu_hk_pkt);
			csp_send(conn, resp);
			LOG_DBG("HK response sent (%zu bytes)", sizeof(struct bac_mcu_hk_pkt));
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

int bac_hk_request(uint8_t peer_addr, struct bac_mcu_hk_pkt *out, uint32_t timeout_ms)
{
	csp_conn_t *conn;
	csp_packet_t *req;
	csp_packet_t *resp;

	if (out == NULL) {
		return -EINVAL;
	}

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

	if (resp->length < sizeof(struct bac_mcu_hk_pkt)) {
		LOG_ERR("HK request: short response (%u < %zu)", resp->length,
			sizeof(struct bac_mcu_hk_pkt));
		csp_buffer_free(resp);
		csp_close(conn);
		return -EMSGSIZE;
	}

	memcpy(out, resp->data, sizeof(struct bac_mcu_hk_pkt));
	csp_buffer_free(resp);
	csp_close(conn);

	return 0;
}
