/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file csp_ports.h
 * @brief CSP port assignments shared between MCU firmware and SBC software.
 *
 * This file is the single source of truth for all CSP service port numbers.
 * Both the Zephyr MCU firmware (flight-segment/) and the F Prime SBC
 * software (sbc/) include this header to prevent port number drift.
 *
 * Port range allocation:
 *   0-6    : libcsp reserved services (CMP, PING, PS, MEMFREE, REBOOT, etc.)
 *   7-9    : reserved
 *   10-19  : BAC application services
 *   20-31  : future expansion
 */

#ifndef BAC_CSP_PORTS_H
#define BAC_CSP_PORTS_H

/* --- libcsp reserved (0-6) --- */
/* These are defined by libcsp itself; listed here for reference only.       */
/* CSP_CMP       0   Connection-less management protocol                    */
/* CSP_PING      1   Ping                                                   */
/* CSP_PS        2   Process list                                           */
/* CSP_MEMFREE   3   Free memory                                            */
/* CSP_REBOOT    4   Reboot                                                 */
/* CSP_BUF_FREE  5   Free buffers                                           */
/* CSP_UPTIME    6   Uptime                                                 */

/* --- BAC application services (10-19) --- */
#define BAC_PORT_HK         10  /**< Housekeeping telemetry request/reply   */
#define BAC_PORT_CMD        11  /**< Telecommand (ground → SBC → MCU)      */
#define BAC_PORT_TLM        12  /**< Telemetry push (MCU → SBC)            */
#define BAC_PORT_HEARTBEAT  13  /**< Heartbeat / node-alive broadcast      */
#define BAC_PORT_FDIR       14  /**< FDIR notifications (anomaly reports)   */
#define BAC_PORT_FILE       15  /**< File transfer (CFDP-lite or custom)   */
#define BAC_PORT_TIME       16  /**< Time distribution (SBC → MCU nodes)   */
#define BAC_PORT_PWR_ALERT  17  /**< Power alert notifications (EPS → SBC) */

#endif /* BAC_CSP_PORTS_H */
