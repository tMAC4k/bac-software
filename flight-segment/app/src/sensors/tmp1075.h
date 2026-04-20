/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_TMP1075_H
#define BAC_SENSORS_TMP1075_H

#include <stdint.h>

/**
 * Read temperature from the on-board TMP1075.
 *
 * The underlying driver uses the `ti,tmp112` compatible as a workaround
 * since upstream Zephyr v3.7.1 does not ship a native TMP1075 binding;
 * the TMP1075 register map is compatible with TMP112 for the basic
 * temperature read (register 0x00, 12-bit, 0.0625 C/LSB).
 *
 * @param out_mC Pointer to int32_t that receives the temperature in
 *               milli-Celsius (e.g. 23500 = 23.5 C). Valid only when
 *               the function returns 0.
 * @return 0 on success, negative errno on failure (EINVAL if out_mC
 *         is NULL, ENODEV if the device is not ready, or the error
 *         returned by the sensor API on fetch/get failure).
 */
int bac_tmp1075_read_mC(int32_t *out_mC);

#endif /* BAC_SENSORS_TMP1075_H */
