/* SPDX-License-Identifier: Apache-2.0 */

#include "param.h"

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>

LOG_MODULE_REGISTER(param, CONFIG_LOG_DEFAULT_LEVEL);

#define PARAM_STACK_SIZE 1024
#define PARAM_PRIORITY   10

static K_THREAD_STACK_DEFINE(param_stack, PARAM_STACK_SIZE);
static struct k_thread param_thread;

/*
 * Read-only parameter table: a parameter id maps to its compile-time config
 * constant. Conditional rows drop out with their feature. Runtime state
 * (mode / rail-state / uptime) is telemetry and lives in the HK packet, not
 * here. Exposing a new parameter is one row, no control-flow change.
 */
struct param_entry {
	uint16_t id;
	int32_t value;
};

static const struct param_entry param_table[] = {
	{BAC_PARAM_RAIL_MON_MS, CONFIG_BAC_RAIL_MONITOR_INTERVAL_MS},
	{BAC_PARAM_HK_PUB_MS, CONFIG_BAC_HK_PUBLISH_INTERVAL_MS},
#if defined(CONFIG_BAC_POWER_RAILS)
	{BAC_PARAM_RAIL_RETRIES, CONFIG_BAC_RAIL_RECOVERY_RETRIES},
	{BAC_PARAM_PGOOD_TO_MS, CONFIG_BAC_RAIL_PGOOD_TIMEOUT_MS},
#endif
#if defined(CONFIG_BAC_PWR_ALERT)
	{BAC_PARAM_3V3_UV_MV, CONFIG_BAC_PWR_3V3_UV_MV},
	{BAC_PARAM_3V3_OV_MV, CONFIG_BAC_PWR_3V3_OV_MV},
	{BAC_PARAM_3V3_OC_MA, CONFIG_BAC_PWR_3V3_OC_MA},
	{BAC_PARAM_5V_UV_MV, CONFIG_BAC_PWR_5V_UV_MV},
	{BAC_PARAM_5V_OV_MV, CONFIG_BAC_PWR_5V_OV_MV},
	{BAC_PARAM_5V_OC_MA, CONFIG_BAC_PWR_5V_OC_MA},
	{BAC_PARAM_BAT_UV_MV, CONFIG_BAC_PWR_BAT_UV_MV},
	{BAC_PARAM_BAT_OV_MV, CONFIG_BAC_PWR_BAT_OV_MV},
	{BAC_PARAM_OT_MC, CONFIG_BAC_PWR_OT_MC},
#endif
};

/* Resolve a parameter id to its value. Returns 0 on success or -ENOENT for an
 * unknown / not-compiled-in id (distinct from the -EMSGSIZE used for a
 * malformed request, so the caller can tell the two failures apart). */
static int8_t get_param(uint16_t id, int32_t *value)
{
	for (size_t i = 0; i < ARRAY_SIZE(param_table); i++) {
		if (param_table[i].id == id) {
			*value = param_table[i].value;
			return 0;
		}
	}
	return -ENOENT;
}

static void param_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *pkt;

	if (csp_bind(&sock, BAC_PORT_PARAM) != CSP_ERR_NONE) {
		LOG_ERR("param server: bind failed on port %d", BAC_PORT_PARAM);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("param server: listen failed");
		return;
	}

	LOG_INF("param server started on port %d", BAC_PORT_PARAM);

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		pkt = csp_read(conn, 1000);
		if (pkt == NULL) {
			csp_close(conn);
			continue;
		}

		struct bac_param_resp resp = {0};

		if (pkt->length >= sizeof(struct bac_param_req)) {
			const struct bac_param_req *req = (const struct bac_param_req *)pkt->data;
			int32_t value = 0;
			const int8_t status = get_param(req->param_id, &value);

			resp.param_id = req->param_id;
			resp.status = status;
			resp.value = (status == 0) ? value : 0;
#if defined(CONFIG_BAC_CSP_TRACE)
			LOG_INF("param read id=0x%04x -> status %d value %d", req->param_id, status,
				resp.value);
#endif
		} else {
			/* Malformed request: distinct from -ENOENT (unknown param) so
			 * the caller can tell a short packet from a bad id. */
			resp.status = -EMSGSIZE;
		}
		csp_buffer_free(pkt);

		csp_packet_t *rp = csp_buffer_get(sizeof(resp));
		if (rp != NULL) {
			memcpy(rp->data, &resp, sizeof(resp));
			rp->length = sizeof(resp);
			csp_send(conn, rp);
		}
		csp_close(conn);
	}
}

void bac_param_server_start(void)
{
	k_thread_create(&param_thread, param_stack, K_THREAD_STACK_SIZEOF(param_stack), param_task,
			NULL, NULL, NULL, PARAM_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&param_thread, "eps_param");
}
