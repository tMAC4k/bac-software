/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_ADS1113_H
#define BAC_SENSORS_ADS1113_H

#include <stdint.h>

/**
 * On-board ADS1113 16-bit ΣΔ ADC wrapper (EPS I2C1 @ 0x48).
 *
 * The ADS1113 is the simplest variant of the ADS111x family: fixed
 * AIN0/AIN1 differential input with no programmable MUX, no PGA
 * selection, and no comparator. The wrapper configures the default
 * ±2.048 V full-scale range (gain = 1), which yields a 62.5 µV LSB
 * across the 16-bit signed output range.
 *
 * Engineering-unit conversion of the conversion result (battery
 * voltage via the BAT_VSNS divider, or current via the TPS1HB08
 * SNS path) is deferred until the analog front-end mapping is
 * confirmed against the EPS schematic. See issue #25 for the
 * pending clarification. Until then this wrapper returns raw
 * counts plus an exact LSB constant in nanovolts, so callers can
 * log, transmit, or post-process without committing to a
 * scaling factor here.
 */

/** Exact LSB of the ±2.048 V range, in nanovolts (62.5 µV = 62500 nV). */
#define BAC_ADS1113_LSB_NV 62500

/**
 * Configure the on-board ADS1113 differential channel.
 *
 * Must be called once before `bac_ads1113_read_raw()`. Sets gain to
 * ±2.048 V FSR, mux to AIN0–AIN1 differential, and uses the default
 * data rate (128 SPS). Safe to call multiple times.
 *
 * @return 0 on success, negative errno on failure (ENODEV if the
 *         device is not ready, or the errno returned by
 *         `adc_channel_setup()`).
 */
int bac_ads1113_init(void);

/**
 * Read one differential AIN0–AIN1 sample.
 *
 * @param out_raw  Pointer that receives the signed 16-bit conversion
 *                 result. Valid only when the function returns 0.
 * @return 0 on success, negative errno on failure (EINVAL for NULL
 *         out_raw, ENODEV if the device is not ready, or the errno
 *         returned by `adc_read()`).
 */
int bac_ads1113_read_raw(int16_t *out_raw);

/**
 * Convert a raw ADS1113 count into microvolts.
 *
 * LSB = 62.5 µV. The implementation uses `(raw * 125) / 2` to keep
 * integer math while preserving the half-LSB precision.
 *
 * @param raw  Signed 16-bit ADC count.
 * @return Voltage in microvolts (signed, range ±2048000 µV).
 */
int32_t bac_ads1113_raw_to_uV(int16_t raw);

#endif /* BAC_SENSORS_ADS1113_H */
