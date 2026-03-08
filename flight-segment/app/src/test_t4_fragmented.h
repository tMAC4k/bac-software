/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T4_FRAGMENTED_H
#define BAC_TEST_T4_FRAGMENTED_H

/**
 * T4: Fragmented HK (64-byte) test.
 *
 * Server: runs HK service, replies with 64-byte HK packet.
 * Client: requests HK, verifies byte-level match.
 * Success: full 64-byte payload received and verified.
 */
void test_t4_run(void);

#endif /* BAC_TEST_T4_FRAGMENTED_H */
