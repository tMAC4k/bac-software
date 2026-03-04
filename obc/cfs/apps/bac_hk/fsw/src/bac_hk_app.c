/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file bac_hk_app.c
 * @brief BAC Housekeeping application.
 *
 * Periodically collects telemetry from:
 *   1. MCU heartbeat/HK packets (forwarded by csp_bridge via SB)
 *   2. Local I2C sensors (INA260 × 2, BNO086)
 *
 * Publishes a consolidated BAC_HK_TlmPkt_t on the cFS Software Bus
 * for downlink by to_lab.
 */

#include "bac_hk_app.h"

static BAC_HK_AppData_t APP;

static CFE_Status_t BAC_HK_Init(void);
static void         BAC_HK_ProcessCommandPacket(const CFE_SB_Buffer_t *buf);
static void         BAC_HK_SendTelemetry(void);
static void         BAC_HK_ReadLocalSensors(void);

/* ------------------------------------------------------------------ */
void BAC_HK_AppMain(void)
{
	CFE_Status_t     status;
	CFE_SB_Buffer_t *buf_ptr = NULL;

	CFE_ES_RegisterApp();

	status = BAC_HK_Init();
	if (status != CFE_SUCCESS) {
		CFE_ES_WriteToSysLog("%s: init failed (0x%08lX)\n",
				     BAC_HK_APP_NAME,
				     (unsigned long)status);
		CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR);
		return;
	}

	CFE_ES_WriteToSysLog("%s: initialized\n", BAC_HK_APP_NAME);

	while (CFE_ES_RunLoop(NULL)) {
		status = CFE_SB_ReceiveBuffer(&buf_ptr, APP.cmd_pipe,
					      CFE_SB_PEND_FOREVER);
		if (status == CFE_SUCCESS) {
			BAC_HK_ProcessCommandPacket(buf_ptr);
		}
	}

	CFE_ES_ExitApp(CFE_ES_RunStatus_APP_EXIT);
}

/* ------------------------------------------------------------------ */
static CFE_Status_t BAC_HK_Init(void)
{
	CFE_Status_t status;

	memset(&APP, 0, sizeof(APP));

	status = CFE_SB_CreatePipe(&APP.cmd_pipe,
				   BAC_HK_PIPE_DEPTH,
				   BAC_HK_PIPE_NAME);
	if (status != CFE_SUCCESS) {
		return status;
	}

	CFE_SB_Subscribe(BAC_HK_CMD_MID, APP.cmd_pipe);
	CFE_SB_Subscribe(BAC_HK_SEND_HK_MID, APP.cmd_pipe);

	/* Initialize telemetry message header */
	CFE_MSG_Init(&APP.tlm_pkt.tlm_hdr.Msg, BAC_HK_TLM_MID,
		     sizeof(APP.tlm_pkt));

	/*
	 * TODO: Open I2C file descriptors for INA260 and BNO086.
	 *
	 *   ina260_main_fd = open("/dev/i2c-1", O_RDWR);
	 *   ioctl(ina260_main_fd, I2C_SLAVE, INA260_MAIN_ADDR);
	 *   ...
	 */

	return CFE_SUCCESS;
}

/* ------------------------------------------------------------------ */
static void BAC_HK_ProcessCommandPacket(const CFE_SB_Buffer_t *buf)
{
	CFE_SB_MsgId_t msg_id = CFE_SB_INVALID_MSG_ID;

	CFE_MSG_GetMsgId(&buf->Msg, &msg_id);

	switch (CFE_SB_MsgIdToValue(msg_id)) {
	case BAC_HK_CMD_MID: {
		CFE_MSG_FcnCode_t cmd_code = 0;

		CFE_MSG_GetFcnCode(&buf->Msg, &cmd_code);
		switch (cmd_code) {
		case BAC_HK_NOOP_CC:
			APP.cmd_count++;
			CFE_EVS_SendEvent(0, CFE_EVS_EventType_INFORMATION,
					  "%s: NOOP (cmd_count=%lu)",
					  BAC_HK_APP_NAME,
					  (unsigned long)APP.cmd_count);
			break;
		case BAC_HK_RESET_CC:
			APP.cmd_count   = 0;
			APP.error_count = 0;
			break;
		default:
			APP.error_count++;
			break;
		}
		break;
	}
	case BAC_HK_SEND_HK_MID:
		BAC_HK_SendTelemetry();
		break;
	default:
		APP.error_count++;
		break;
	}
}

/* ------------------------------------------------------------------ */
static void BAC_HK_SendTelemetry(void)
{
	BAC_HK_ReadLocalSensors();

	APP.tlm_pkt.cmd_count   = APP.cmd_count;
	APP.tlm_pkt.error_count = APP.error_count;

	/* TODO: copy latest MCU heartbeats from csp_bridge SB messages */

	CFE_SB_TimeStampMsg(&APP.tlm_pkt.tlm_hdr.Msg);
	CFE_SB_TransmitMsg(&APP.tlm_pkt.tlm_hdr.Msg, true);
}

/* ------------------------------------------------------------------ */
static void BAC_HK_ReadLocalSensors(void)
{
	/*
	 * TODO: Read INA260 × 2 via I2C (voltage, current, power)
	 * TODO: Read BNO086 IMU via I2C (quaternion, temperature)
	 *
	 * For now, all sensor fields remain zeroed.
	 */
}
