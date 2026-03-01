/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T2_CSP_PING_H
#define BAC_TEST_T2_CSP_PING_H

/**
 * T2: CSP Ping test.
 *
 * Server: binds to CSP_ANY and runs csp_service_handler().
 * Client: sends 10 pings with 1 s timeout, logs RTT.
 * Success: all 10 pings return valid RTT.
 */
void test_t2_run(void);

#endif /* BAC_TEST_T2_CSP_PING_H */
