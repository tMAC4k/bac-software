/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file bac_hk_app.h
 * @brief BAC Housekeeping application — public header.
 *
 * Collects telemetry from:
 *   - MCU nodes (heartbeats and HK packets via csp_bridge / SB)
 *   - Local I2C sensors on the CM5 carrier board:
 *     - 2× INA260 current/power monitors
 *     - BNO086 IMU (orientation, temperature)
 */

#ifndef BAC_HK_APP_H
#define BAC_HK_APP_H

#include "cfe.h"
#include <bac/msg_defs.h>
#include <bac/node_ids.h>

/* ── App metadata ──────────────────────────────────────────────────── */
#define BAC_HK_APP_NAME     "BAC_HK"
#define BAC_HK_PIPE_NAME    "BAC_HK_CMD_PIPE"
#define BAC_HK_PIPE_DEPTH   16

/* ── cFS Message IDs ───────────────────────────────────────────────── */
#define BAC_HK_CMD_MID      0x1910
#define BAC_HK_SEND_HK_MID  0x1911
#define BAC_HK_TLM_MID      0x0910

/* ── Command codes ─────────────────────────────────────────────────── */
#define BAC_HK_NOOP_CC      0
#define BAC_HK_RESET_CC     1

/* ── OBC-local sensor data ─────────────────────────────────────────── */
typedef struct {
	uint16 vbus_mV;    /**< INA260 bus voltage (mV)                  */
	int16  ibus_mA;    /**< INA260 bus current (mA, signed)          */
	uint32 power_mW;   /**< INA260 power (mW)                       */
} BAC_HK_INA260_t;

typedef struct {
	int16 quat_w;      /**< BNO086 quaternion W (Q14 fixed-point)   */
	int16 quat_x;      /**< BNO086 quaternion X                     */
	int16 quat_y;      /**< BNO086 quaternion Y                     */
	int16 quat_z;      /**< BNO086 quaternion Z                     */
	int16 temp_dC;     /**< BNO086 temperature (deci-Celsius)       */
} BAC_HK_IMU_t;

/* ── Housekeeping telemetry packet ─────────────────────────────────── */
typedef struct {
	CFE_MSG_TelemetryHeader_t tlm_hdr;

	/* OBC status */
	uint32 uptime_s;
	uint32 cmd_count;
	uint32 error_count;

	/* MCU node last-known state */
	struct bac_heartbeat_msg mcu1_hb;
	struct bac_heartbeat_msg mcu2_hb;

	/* Local sensors */
	BAC_HK_INA260_t ina260_main;   /**< 5V_MAIN rail              */
	BAC_HK_INA260_t ina260_aux;    /**< 3V3_AUX rail              */
	BAC_HK_IMU_t    imu;           /**< BNO086 orientation + temp */
} BAC_HK_TlmPkt_t;

/* ── Application state ─────────────────────────────────────────────── */
typedef struct {
	CFE_SB_PipeId_t  cmd_pipe;
	BAC_HK_TlmPkt_t tlm_pkt;
	uint32           cmd_count;
	uint32           error_count;
} BAC_HK_AppData_t;

void BAC_HK_AppMain(void);

#endif /* BAC_HK_APP_H */
