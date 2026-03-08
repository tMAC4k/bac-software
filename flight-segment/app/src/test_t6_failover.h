/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_TEST_T6_FAILOVER_H
#define BAC_TEST_T6_FAILOVER_H

/**
 * T6: CAN_1 → CAN_2 failover test (DEFERRED).
 *
 * Requires bacBus v4r1 + dual ATA6571 transceiver hardware.
 * Will be implemented when MCU carrier boards are available.
 */
void test_t6_run(void);

#endif /* BAC_TEST_T6_FAILOVER_H */
