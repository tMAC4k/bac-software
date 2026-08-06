/* SPDX-License-Identifier: Apache-2.0 */

#ifndef ROCI_MCU1_NODE_H
#define ROCI_MCU1_NODE_H

/**
 * Start the MCU-1 radio-node application.
 *
 * CSP must already be initialized at BAC_NODE_MCU1. The function starts the
 * common MCU services and then parks the main thread permanently.
 */
void roci_mcu1_node_run(void);

#endif /* ROCI_MCU1_NODE_H */
