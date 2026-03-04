/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file bac_cam_app.c
 * @brief BAC Camera capture application.
 *
 * Captures images from dual CSI cameras via libcamera (Linux userspace).
 * Images are stored to non-volatile storage and metadata is published
 * on the cFS Software Bus.
 *
 * This is a scaffold — the libcamera integration will be implemented
 * once the Yocto image for the CM5 is ready.
 */

#include "bac_cam_app.h"
#include <string.h>

static BAC_CAM_AppData_t APP;

static CFE_Status_t BAC_CAM_Init(void);
static void         BAC_CAM_ProcessCommandPacket(const CFE_SB_Buffer_t *buf);
static void         BAC_CAM_CaptureImage(uint8 cam_id);

/* ------------------------------------------------------------------ */
void BAC_CAM_AppMain(void)
{
	CFE_Status_t     status;
	CFE_SB_Buffer_t *buf_ptr = NULL;

	CFE_ES_RegisterApp();

	status = BAC_CAM_Init();
	if (status != CFE_SUCCESS) {
		CFE_ES_WriteToSysLog("%s: init failed (0x%08lX)\n",
				     BAC_CAM_APP_NAME,
				     (unsigned long)status);
		CFE_ES_ExitApp(CFE_ES_RunStatus_APP_ERROR);
		return;
	}

	CFE_ES_WriteToSysLog("%s: initialized — dual CSI cameras\n",
			     BAC_CAM_APP_NAME);

	while (CFE_ES_RunLoop(NULL)) {
		status = CFE_SB_ReceiveBuffer(&buf_ptr, APP.cmd_pipe,
					      CFE_SB_PEND_FOREVER);
		if (status == CFE_SUCCESS) {
			BAC_CAM_ProcessCommandPacket(buf_ptr);
		}
	}

	CFE_ES_ExitApp(CFE_ES_RunStatus_APP_EXIT);
}

/* ------------------------------------------------------------------ */
static CFE_Status_t BAC_CAM_Init(void)
{
	CFE_Status_t status;

	memset(&APP, 0, sizeof(APP));

	status = CFE_SB_CreatePipe(&APP.cmd_pipe,
				   BAC_CAM_PIPE_DEPTH,
				   BAC_CAM_PIPE_NAME);
	if (status != CFE_SUCCESS) {
		return status;
	}

	CFE_SB_Subscribe(BAC_CAM_CMD_MID, APP.cmd_pipe);
	CFE_SB_Subscribe(BAC_CAM_SEND_HK_MID, APP.cmd_pipe);

	/* Initialize image metadata message header */
	CFE_MSG_Init(&APP.last_meta.tlm_hdr.Msg, BAC_CAM_HK_TLM_MID,
		     sizeof(APP.last_meta));

	/*
	 * TODO: Initialize libcamera.
	 *
	 *   - Enumerate available cameras (expect 2 CSI)
	 *   - Configure resolution, format, exposure
	 *   - Ensure /cf/images/ directory exists
	 */

	return CFE_SUCCESS;
}

/* ------------------------------------------------------------------ */
static void BAC_CAM_ProcessCommandPacket(const CFE_SB_Buffer_t *buf)
{
	CFE_SB_MsgId_t msg_id = CFE_SB_INVALID_MSG_ID;

	CFE_MSG_GetMsgId(&buf->Msg, &msg_id);

	switch (CFE_SB_MsgIdToValue(msg_id)) {
	case BAC_CAM_CMD_MID: {
		CFE_MSG_FcnCode_t cmd_code = 0;

		CFE_MSG_GetFcnCode(&buf->Msg, &cmd_code);
		switch (cmd_code) {
		case BAC_CAM_NOOP_CC:
			APP.cmd_count++;
			CFE_EVS_SendEvent(0, CFE_EVS_EventType_INFORMATION,
					  "%s: NOOP (captures=%lu)",
					  BAC_CAM_APP_NAME,
					  (unsigned long)APP.capture_count);
			break;
		case BAC_CAM_RESET_CC:
			APP.cmd_count     = 0;
			APP.error_count   = 0;
			APP.capture_count = 0;
			break;
		case BAC_CAM_CAPTURE_CC:
			/* TODO: extract cam_id from command payload */
			BAC_CAM_CaptureImage(BAC_CAM_ID_PRIMARY);
			break;
		default:
			APP.error_count++;
			break;
		}
		break;
	}
	case BAC_CAM_SEND_HK_MID:
		/* Publish last capture metadata */
		CFE_SB_TimeStampMsg(&APP.last_meta.tlm_hdr.Msg);
		CFE_SB_TransmitMsg(&APP.last_meta.tlm_hdr.Msg, true);
		break;
	default:
		APP.error_count++;
		break;
	}
}

/* ------------------------------------------------------------------ */
static void BAC_CAM_CaptureImage(uint8 cam_id)
{
	/*
	 * TODO: Capture image via libcamera.
	 *
	 *   1. Request frame from camera[cam_id]
	 *   2. Save to /cf/images/img_<seq>.raw
	 *   3. Populate APP.last_meta with filename, size, timestamp
	 *   4. Publish metadata on SB
	 *   5. Increment APP.capture_count
	 *
	 * For now, just log the attempt.
	 */

	CFE_EVS_SendEvent(2, CFE_EVS_EventType_INFORMATION,
			  "%s: capture requested cam=%u (not yet implemented)",
			  BAC_CAM_APP_NAME, (unsigned int)cam_id);

	APP.capture_count++;
}
