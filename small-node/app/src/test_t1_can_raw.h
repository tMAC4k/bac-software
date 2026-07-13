/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T1_CAN_RAW_H
#define BAC_TEST_T1_CAN_RAW_H

/**
 * T1: Raw CAN TX/RX test.
 *
 * Server: listens for 100 frames, counts received.
 * Client: sends 100 frames with sequence numbers at 100 ms intervals.
 * Success: all 100 frames received without error at 500 kbps.
 */
void test_t1_run(void);

#endif /* BAC_TEST_T1_CAN_RAW_H */
