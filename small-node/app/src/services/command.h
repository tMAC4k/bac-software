/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_COMMAND_H
#define BAC_SERVICES_COMMAND_H

#include <stdint.h>

#include <bac/msg_defs.h>

/**
 * Optional node-specific telecommand executor.
 *
 * The common command service handles BAC_CMD_NOP and BAC_CMD_REBOOT. All
 * other command identifiers are offered to this callback. Return 0 when the
 * command was accepted or a negative errno-style value when it was refused.
 */
typedef int (*bac_cmd_exec_fn_t)(const struct bac_cmd_msg *cmd);

/**
 * Start the telecommand server.
 *
 * Spawns a thread that listens on CSP port BAC_PORT_CMD, rejects messages for
 * another CSP node, executes common or node-specific commands, and replies
 * with a bac_cmd_resp carrying the execution status on the same connection.
 *
 * @param node_address CSP address owned by this firmware image.
 * @param exec_fn Optional handler for commands other than NOP and REBOOT.
 */
void bac_cmd_server_start(uint8_t node_address, bac_cmd_exec_fn_t exec_fn);

#endif /* BAC_SERVICES_COMMAND_H */
