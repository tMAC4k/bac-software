/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T3_HEARTBEAT_H
#define BAC_TEST_T3_HEARTBEAT_H

/**
 * T3: Heartbeat 2 Hz / 10 min test.
 *
 * Both nodes TX and RX heartbeats simultaneously.
 * Runs for 10 minutes, reports sequence gaps.
 * Success: heartbeat counter increments without gaps.
 */
void test_t3_run(void);

#endif /* BAC_TEST_T3_HEARTBEAT_H */
