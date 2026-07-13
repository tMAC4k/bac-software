/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file csp_ports.h
 * @brief CSP port assignments shared between MCU firmware and SBC software.
 *
 * This file is the single source of truth for all CSP service port numbers.
 * Both the Zephyr MCU firmware (small-node/) and the F Prime SBC
 * software (large-node/) include this header to prevent port number drift.
 *
 * Port range allocation (per TN-001 Appendix B):
 *   0-6    : libcsp reserved services (CMP, PING, PS, MEMFREE, REBOOT, etc.)
 *   7      : reserved
 *   8-18   : BAC application services
 *   19-31  : future expansion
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

/* --- BAC application services (8-18) — per TN-001 Appendix B --- */
#define BAC_PORT_HEARTBEAT   8  /**< Heartbeat / node-alive broadcast      */
#define BAC_PORT_SYNC        9  /**< SYNC — measurement trigger broadcast  */
#define BAC_PORT_TIME       10  /**< Time distribution (SBC → MCU nodes)   */
#define BAC_PORT_HK         11  /**< Housekeeping telemetry request/reply  */
#define BAC_PORT_CMD        12  /**< Telecommand (ground → SBC → MCU)     */
#define BAC_PORT_PARAM      13  /**< Parameter read (SBC ↔ MCU)           */
#define BAC_PORT_FUNC       14  /**< Function call (SBC → MCU)            */
#define BAC_PORT_VERIFY     15  /**< Verification report (MCU → SBC)      */
#define BAC_PORT_PWR_ALERT  16  /**< Power alert notifications (EPS → SBC) */
#define BAC_PORT_FDIR       17  /**< FDIR notifications (anomaly reports)  */
#define BAC_PORT_FILE       18  /**< File transfer (CFDP-lite or custom)  */

#endif /* BAC_CSP_PORTS_H */
