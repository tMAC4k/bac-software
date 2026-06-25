/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_EPS_NODE_H
#define BAC_EPS_NODE_H

#include <bac/msg_defs.h> /* enum bac_node_state */

/**
 * Set the EPS operating mode (NOMINAL or SAFE) and apply the matching power
 * policy: SAFE sheds the non-essential 5V rail and keeps 3V3 + AUX up;
 * NOMINAL restores the 5V rail. Idempotent. Called from the SAFE_MODE input
 * edge, the telecommand handler, and autonomous FDIR.
 */
void bac_eps_set_mode(enum bac_node_state mode);

/** @return the current EPS operating mode (enum bac_node_state). */
enum bac_node_state bac_eps_get_mode(void);

/**
 * EPS node application entry point.
 *
 * Orchestrates the EPS node bring-up sequence (LED indicator, CAN2 enable,
 * power-rail power-up, heartbeat TX, HK responder + publisher, telecommand
 * server, and the rail-health monitor) and then blocks on the main thread.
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
