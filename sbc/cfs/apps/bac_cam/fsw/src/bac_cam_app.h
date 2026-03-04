/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file bac_cam_app.h
 * @brief BAC Camera capture application — public header.
 *
 * Manages the dual CSI cameras on the CM5 carrier board:
 *   - CAM0: primary payload camera
 *   - CAM1: secondary / star tracker camera
 *
 * Captures are triggered by ground command or scheduled by sch_lab.
 * Images are stored to /cf/images/ (cFE virtual filesystem) and
 * metadata is published on the cFS Software Bus.
 */

#ifndef BAC_CAM_APP_H
#define BAC_CAM_APP_H

#include "cfe.h"

/* ── App metadata ──────────────────────────────────────────────────── */
#define BAC_CAM_APP_NAME    "BAC_CAM"
#define BAC_CAM_PIPE_NAME   "BAC_CAM_CMD_PIPE"
#define BAC_CAM_PIPE_DEPTH  8

/* ── cFS Message IDs ───────────────────────────────────────────────── */
#define BAC_CAM_CMD_MID     0x1920
#define BAC_CAM_SEND_HK_MID 0x1921
#define BAC_CAM_HK_TLM_MID  0x0920

/* ── Command codes ─────────────────────────────────────────────────── */
#define BAC_CAM_NOOP_CC     0
#define BAC_CAM_RESET_CC    1
#define BAC_CAM_CAPTURE_CC  2    /**< Trigger single image capture      */

/* ── Camera identifiers ────────────────────────────────────────────── */
#define BAC_CAM_ID_PRIMARY   0   /**< CAM0 — payload camera             */
#define BAC_CAM_ID_SECONDARY 1   /**< CAM1 — star tracker / secondary   */

/* ── Image metadata (published on SB after capture) ────────────────── */
typedef struct {
	CFE_MSG_TelemetryHeader_t tlm_hdr;
	uint8    cam_id;               /**< Which camera took the image    */
	uint32   seq_num;              /**< Monotonic image sequence number*/
	uint32   timestamp_s;          /**< Capture time (mission elapsed) */
	uint32   file_size_bytes;      /**< Raw image file size            */
	char     filename[64];         /**< Path in cFE virtual filesystem */
} BAC_CAM_ImgMeta_t;

/* ── Application state ─────────────────────────────────────────────── */
typedef struct {
	CFE_SB_PipeId_t   cmd_pipe;
	uint32            cmd_count;
	uint32            error_count;
	uint32            capture_count;
	BAC_CAM_ImgMeta_t last_meta;
} BAC_CAM_AppData_t;

void BAC_CAM_AppMain(void);

#endif /* BAC_CAM_APP_H */
