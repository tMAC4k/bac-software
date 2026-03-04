/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file csp_bridge_app.c
 * @brief CSP ↔ cFS Software Bus bridge application.
 *
 * Architecture:
 *
 *   MCU nodes ──CAN──→ [SocketCAN] ──→ libcsp ──→ csp_bridge ──→ cFS SB
 *   cFS SB ──→ csp_bridge ──→ libcsp ──→ [SocketCAN] ──CAN──→ MCU nodes
 *
 * The bridge runs two tasks:
 *   1. Main task: listens on cFS SB for commands and housekeeping requests.
 *   2. CSP RX task (child): blocks on csp_accept() and publishes incoming
 *      CSP packets as cFS SB messages.
 *
 * This is a scaffold — the full implementation will be done once libcsp
 * is available on the SBC Linux image (Yocto recipe).
 */

#include "csp_bridge_app.h"

/* Application global data */
static CSP_BRIDGE_AppData_t APP;

/* Forward declarations */
static CFE_Status_t CSP_BRIDGE_Init(void);
static void         CSP_BRIDGE_ProcessCommandPacket(const CFE_SB_Buffer_t *buf);

/* ------------------------------------------------------------------ */
void CSP_BRIDGE_AppMain(void)
{
	CFE_Status_t        status;
	CFE_SB_Buffer_t    *buf_ptr = NULL;

	/* Register with Executive Services */
	CFE_ES_RegisterApp();

	status = CSP_BRIDGE_Init();
	if (status != CFE_SUCCESS) {
		CFE_ES_WriteToSysLog("%s: init failed (0x%08lX)\n",
				     CSP_BRIDGE_APP_NAME,
				     (unsigned long)status);
		/* Allow cFE to clean up */
		CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR);
		return;
	}

	CFE_ES_WriteToSysLog("%s: initialized — SBC node %d, CAN interface ready\n",
			     CSP_BRIDGE_APP_NAME, BAC_NODE_SBC);

	/* ── Main loop ─────────────────────────────────────────────── */
	while (CFE_ES_RunLoop(NULL)) {
		status = CFE_SB_ReceiveBuffer(&buf_ptr, APP.cmd_pipe,
					      CFE_SB_PEND_FOREVER);
		if (status == CFE_SUCCESS) {
			CSP_BRIDGE_ProcessCommandPacket(buf_ptr);
		}
	}

	CFE_ES_ExitApp(CFE_ES_RunStatus_APP_EXIT);
}

/* ------------------------------------------------------------------ */
static CFE_Status_t CSP_BRIDGE_Init(void)
{
	CFE_Status_t status;

	memset(&APP, 0, sizeof(APP));

	/* Create command pipe */
	status = CFE_SB_CreatePipe(&APP.cmd_pipe,
				   CSP_BRIDGE_PIPE_DEPTH,
				   CSP_BRIDGE_PIPE_NAME);
	if (status != CFE_SUCCESS) {
		return status;
	}

	/* Subscribe to command and housekeeping request messages */
	CFE_SB_Subscribe(CSP_BRIDGE_CMD_MID, APP.cmd_pipe);
	CFE_SB_Subscribe(CSP_BRIDGE_SEND_HK_MID, APP.cmd_pipe);

	/*
	 * TODO: Initialize libcsp here once available on Yocto image.
	 *
	 *   csp_init();
	 *   csp_can_socketcan_open_and_add_interface("can0", ...);
	 *   csp_route_start_task(500, 0);
	 *
	 * Then spawn a child task for CSP RX:
	 *   CFE_ES_CreateChildTask(&rx_task_id, "CSP_RX",
	 *                          CSP_BRIDGE_RxTask, ...);
	 */

	return CFE_SUCCESS;
}

/* ------------------------------------------------------------------ */
static void CSP_BRIDGE_ProcessCommandPacket(const CFE_SB_Buffer_t *buf)
{
	CFE_SB_MsgId_t msg_id = CFE_SB_INVALID_MSG_ID;

	CFE_MSG_GetMsgId(&buf->Msg, &msg_id);

	switch (CFE_SB_MsgIdToValue(msg_id)) {
	case CSP_BRIDGE_CMD_MID: {
		CFE_MSG_FcnCode_t cmd_code = 0;

		CFE_MSG_GetFcnCode(&buf->Msg, &cmd_code);
		switch (cmd_code) {
		case CSP_BRIDGE_NOOP_CC:
			CFE_EVS_SendEvent(0, CFE_EVS_EventType_INFORMATION,
					  "%s: NOOP command received",
					  CSP_BRIDGE_APP_NAME);
			break;
		case CSP_BRIDGE_RESET_CC:
			APP.csp_rx_count = 0;
			APP.csp_tx_count = 0;
			APP.error_count  = 0;
			CFE_EVS_SendEvent(1, CFE_EVS_EventType_INFORMATION,
					  "%s: counters reset",
					  CSP_BRIDGE_APP_NAME);
			break;
		default:
			APP.error_count++;
			break;
		}
		break;
	}
	case CSP_BRIDGE_SEND_HK_MID:
		/*
		 * TODO: Publish housekeeping telemetry packet with
		 * csp_rx_count, csp_tx_count, error_count, libcsp stats.
		 */
		break;
	default:
		APP.error_count++;
		break;
	}
}
