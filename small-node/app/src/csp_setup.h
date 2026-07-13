/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_CSP_SETUP_H
#define BAC_CSP_SETUP_H

#include <stdint.h>

/**
 * Initialize libcsp with the CAN interface and start the router task. On
 * boards with a `can-redundant` alias the redundant bus is also opened in
 * standby for failover.
 *
 * @return 0 on success, negative errno on failure.
 */
int bac_csp_init(void);

/**
 * Switch the default CSP route to the redundant CAN bus after a primary-bus
 * failure. One-way and idempotent. No-op on boards without a redundant bus or
 * if the redundant interface failed to open. Needs on-bus (T6) validation.
 */
void bac_csp_failover(void);

/**
 * Read the active CAN interface CSP counters: successfully sent and received
 * packets, and the sum of tx + rx errors. Outputs are zeroed if no interface
 * is up.
 */
void bac_csp_get_stats(uint32_t *tx, uint32_t *rx, uint32_t *err);

#endif /* BAC_CSP_SETUP_H */
