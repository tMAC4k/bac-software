/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file csp_bridge_app.h
 * @brief CSP ↔ cFS Software Bus bridge — public header.
 *
 * This application bridges CubeSat Space Protocol (CSP) traffic from
 * the MCU nodes (via SocketCAN / libcsp) onto the cFS Software Bus,
 * and forwards SB commands back out to CSP destinations.
 */

#ifndef CSP_BRIDGE_APP_H
#define CSP_BRIDGE_APP_H

#include "cfe.h"
#include <bac/csp_ports.h>
#include <bac/node_ids.h>
#include <bac/msg_defs.h>

/* ── App metadata ──────────────────────────────────────────────────── */
#define CSP_BRIDGE_APP_NAME     "CSP_BRIDGE"
#define CSP_BRIDGE_PIPE_NAME    "CSP_BRIDGE_CMD_PIPE"
#define CSP_BRIDGE_PIPE_DEPTH   16

/* ── cFS Message IDs (application-specific, mission-assigned) ────── */
#define CSP_BRIDGE_CMD_MID      0x1900
#define CSP_BRIDGE_SEND_HK_MID  0x1901
#define CSP_BRIDGE_HK_TLM_MID   0x0900

/* ── Command codes ─────────────────────────────────────────────────── */
#define CSP_BRIDGE_NOOP_CC      0
#define CSP_BRIDGE_RESET_CC     1

/* ── Application state ─────────────────────────────────────────────── */
typedef struct {
	CFE_SB_PipeId_t cmd_pipe;       /**< SB command pipe                 */
	uint32          csp_rx_count;   /**< Packets received from CSP       */
	uint32          csp_tx_count;   /**< Packets sent to CSP             */
	uint32          error_count;    /**< Cumulative error counter        */
} CSP_BRIDGE_AppData_t;

/* ── Entry point (called by cFE ES from startup script) ────────────── */
void CSP_BRIDGE_AppMain(void);

#endif /* CSP_BRIDGE_APP_H */
