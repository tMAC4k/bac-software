/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_TMP1075_H
#define BAC_SENSORS_TMP1075_H

#include <errno.h>
#include <stdint.h>

/**
 * On-board TMP1075 temperature sensor wrapper (EPS I2C1 @ 0x49).
 *
 * The underlying driver uses the `ti,tmp112` compatible as a workaround
 * since upstream Zephyr v3.7.1 does not ship a native TMP1075 binding;
 * the TMP1075 register map is compatible with TMP112 for the basic
 * temperature read (register 0x00, 12-bit, 0.0625 C/LSB).
 *
 * When `CONFIG_BAC_SENSOR_TMP1075` is disabled the helper resolves to
 * a `static inline` no-op returning `-ENODEV` at compile time, so
 * callers (e.g. hk.c) do not need their own `#ifdef` guard around the
 * call site. This mirrors the pattern established by the watchdog,
 * fdir and ADS1113 helpers.
 */

#ifdef CONFIG_BAC_SENSOR_TMP1075

/**
 * Read temperature from the on-board TMP1075.
 *
 * @param out_mC Pointer to int32_t that receives the temperature in
 *               milli-Celsius (e.g. 23500 = 23.5 C). Valid only when
 *               the function returns 0.
 * @return 0 on success, negative errno on failure (EINVAL if out_mC
 *         is NULL, ENODEV if the device is not ready, or the error
 *         returned by the sensor API on fetch/get failure).
 */
int bac_tmp1075_read_mC(int32_t *out_mC);

#else /* !CONFIG_BAC_SENSOR_TMP1075 */

static inline int bac_tmp1075_read_mC(int32_t *out_mC)
{
	(void)out_mC;
	return -ENODEV;
}

#endif /* CONFIG_BAC_SENSOR_TMP1075 */

#endif /* BAC_SENSORS_TMP1075_H */
