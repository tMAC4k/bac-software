/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_EPS_NODE_H
#define BAC_EPS_NODE_H

/**
 * EPS node application entry point.
 *
 * Orchestrates the EPS node bring-up sequence (CAN2 enable, heartbeat TX,
 * HK responder, LED state indicator) and then blocks on the main thread.
 * Service threads run in the background, so this function does not return
 * under normal operation.
 *
 * Pre-conditions: CSP must already be initialised by the caller (see
 * `bac_csp_init` in csp_setup.c). The external watchdog kick service
 * should be started before this call so the first WDI edge lands inside
 * the TPS3813K33 timeout window.
 *
 * Called from main.c when `CONFIG_BAC_NODE_EPS=y`.
 */
void bac_eps_node_run(void);

#endif /* BAC_EPS_NODE_H */
