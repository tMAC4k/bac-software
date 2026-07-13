/* SPDX-License-Identifier: Apache-2.0 */

#include "fdir.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>
#include <bac/node_ids.h>

LOG_MODULE_REGISTER(fdir, CONFIG_LOG_DEFAULT_LEVEL);

void bac_fdir_send(enum bac_fdir_severity severity, uint8_t subsystem, uint16_t error_code,
		   uint32_t context)
{
	csp_conn_t *conn;
	csp_packet_t *pkt;
	struct bac_fdir_alert *alert;

	/* Zero timeout: never block the caller. If the routing layer can
	 * not provide a connection right now, the alert is dropped — FDIR
	 * is diagnostic, not transactional. CSP_PRIO_HIGH so anomaly
	 * notifications outrun routine HK and heartbeat traffic on the
	 * bus regardless of severity; per-severity priority can be
	 * introduced later when subsystem / error-code enums land. */
	conn = csp_connect(CSP_PRIO_HIGH, BAC_NODE_SBC, BAC_PORT_FDIR, 0, CSP_O_NONE);
	if (conn == NULL) {
		LOG_WRN("FDIR drop: connect to SBC (node %d) failed (sev=%u sub=%u err=%u)",
			BAC_NODE_SBC, (unsigned)severity, subsystem, error_code);
		return;
	}

	pkt = csp_buffer_get(sizeof(struct bac_fdir_alert));
	if (pkt == NULL) {
		LOG_WRN("FDIR drop: buffer alloc failed (sev=%u sub=%u err=%u)", (unsigned)severity,
			subsystem, error_code);
		csp_close(conn);
		return;
	}

	/* Capture the timestamp into a local before writing it to the packet:
	 * csp_send below takes ownership of pkt and may free `alert` before
	 * the trailing LOG_DBG runs, so reading alert->timestamp_s there
	 * would be use-after-free. */
	const uint32_t timestamp_s = k_uptime_get_32() / 1000U;

	alert = (struct bac_fdir_alert *)pkt->data;
	alert->severity = (uint8_t)severity;
	alert->subsystem = subsystem;
	alert->error_code = error_code;
	alert->timestamp_s = timestamp_s;
	alert->context = context;

	pkt->length = sizeof(struct bac_fdir_alert);

	/* csp_send takes ownership of the packet on entry; on send failure
	 * libcsp frees the buffer internally (see csp.h). No manual free,
	 * and `alert` must not be dereferenced after this point. */
	csp_send(conn, pkt);
	csp_close(conn);

	LOG_DBG("FDIR sent: sev=%u sub=%u err=%u ctx=0x%08x ts=%u s", (unsigned)severity, subsystem,
		error_code, context, timestamp_s);
}
