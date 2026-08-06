/* SPDX-License-Identifier: Apache-2.0 */

#ifndef ROCI_MCU2_NODE_H
#define ROCI_MCU2_NODE_H

/**
 * Start the MCU-2 radio-node application.
 *
 * CSP must already be initialized at BAC_NODE_MCU2. The function starts the
 * common MCU services and then parks the main thread permanently.
 */
void roci_mcu2_node_run(void);

#endif /* ROCI_MCU2_NODE_H */
