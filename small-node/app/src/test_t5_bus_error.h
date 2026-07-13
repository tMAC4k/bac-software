/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T5_BUS_ERROR_H
#define BAC_TEST_T5_BUS_ERROR_H

/**
 * T5: Bus Error Recovery test.
 *
 * Runs heartbeat + HK exchange continuously.
 * Manual CAN bus disconnect/reconnect during test.
 * Monitors CAN error counters via can_get_state().
 * Success: communication resumes within heartbeat timeout (1.5 s).
 */
void test_t5_run(void);

#endif /* BAC_TEST_T5_BUS_ERROR_H */
