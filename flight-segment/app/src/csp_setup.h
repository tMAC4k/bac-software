/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_CSP_SETUP_H
#define BAC_CSP_SETUP_H

/**
 * Initialize libcsp with CAN interface and start the router task.
 *
 * @return 0 on success, negative errno on failure.
 */
int bac_csp_init(void);

#endif /* BAC_CSP_SETUP_H */
