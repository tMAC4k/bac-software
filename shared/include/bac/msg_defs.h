/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file msg_defs.h
 * @brief Common message structures shared between MCU firmware and OBC.
 *
 * All structs in this file are packed and use fixed-width types to ensure
 * identical layout on ARM Cortex-M4 (MCU) and ARM Cortex-A76 (OBC).
 */

#ifndef BAC_MSG_DEFS_H
#define BAC_MSG_DEFS_H

#include <stdint.h>

/**
 * @brief Heartbeat payload (11 bytes).
 *
 * Sent periodically by each node to announce liveness.
 * Defined in TN-001 §5.3.2.
 */
struct __attribute__((packed)) bac_heartbeat_msg {
	uint8_t  node_state;   /**< FSM state of the sending node              */
	uint16_t error_count;  /**< Cumulative error counter                   */
	uint32_t uptime_s;     /**< Seconds since last boot                    */
	uint32_t seq;          /**< Monotonic sequence number                  */
};

/**
 * @brief Housekeeping telemetry packet.
 *
 * Collected by MCU nodes and forwarded to OBC on request or push.
 */
struct __attribute__((packed)) bac_hk_tlm {
	uint32_t uptime_s;     /**< Node uptime in seconds                     */
	uint16_t error_count;  /**< Cumulative error counter                   */
	int16_t  temp_mC;      /**< Board temperature in milli-Celsius         */
	uint16_t vbus_mV;      /**< Bus voltage in millivolts                  */
	uint16_t ibus_mA;      /**< Bus current in milliamps                   */
	uint32_t can_tx_count; /**< CAN frames transmitted                     */
	uint32_t can_rx_count; /**< CAN frames received                        */
	uint32_t can_err;      /**< CAN error counter                          */
};

#endif /* BAC_MSG_DEFS_H */
