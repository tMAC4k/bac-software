/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_COMMAND_H
#define BAC_SERVICES_COMMAND_H

/**
 * Start the telecommand server.
 *
 * Spawns a thread that listens on CSP port BAC_PORT_CMD, executes
 * bac_cmd_msg telecommands forwarded by the SBC (rail / charger /
 * load-switch control, safe-mode entry and exit, reboot) by calling the
 * power and EPS-mode APIs, and replies with a bac_cmd_resp carrying the
 * execution status on the same connection.
 *
 * Called from bac_eps_node_run after CSP is up.
 */
void bac_cmd_server_start(void);

#endif /* BAC_SERVICES_COMMAND_H */
