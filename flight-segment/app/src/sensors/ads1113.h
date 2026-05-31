/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_ADS1113_H
#define BAC_SENSORS_ADS1113_H

#include <errno.h>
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
 *
 * When `CONFIG_BAC_SENSOR_ADS1113` is disabled the helpers resolve
 * to `static inline` no-ops at compile time, so callers (e.g.
 * main.c) do not need their own `#ifdef` guard around the call
 * site. This mirrors the pattern established by the watchdog and
 * fdir helpers.
 */

/** Exact LSB of the ±2.048 V range, in nanovolts (62.5 µV = 62500 nV). */
#define BAC_ADS1113_LSB_NV 62500

/**
 * Battery-voltage divider on the EPS Main Board v2r3.
 *
 * R207 (top, 90 kΩ 1%) and R208 (bottom, 16 kΩ 1%) form a divider on the
 * BAT_VSNS net feeding the ADS1113 input. Values extracted from
 * ``bac-hardware/eps/main-board/kicad10/battery-pack.kicad_sch`` (v2r3).
 *
 * The README (§11.2) describes this divider as "sized for up to 4s battery
 * pack as-is". For the Dev Kit v1 2s2p pack (max 8.4 V), the divider gives
 * 1.27 V at the ADC, well inside the ±2.048 V FSR with ~14-bit effective
 * resolution.
 *
 * Conversion (single-ended interpretation, AIN0 = BAT_VSNS, AIN1 = GND):
 *   V_BAT = V_ADC × (R207 + R208) / R208
 *   V_BAT_mV = raw × LSB_uV × (R207 + R208) / (R208 × 1000)
 *            = raw × 62.5 × 106 / 16000
 *            = raw × 6625 / 16000   (~0.414 mV per count)
 *
 * If the ADS1113 inputs turn out to be wired differentially across the
 * TPS1HB08 load switch instead (AIN0 = BAT_VSNS, AIN1 = LSW_VSNS), the
 * raw reading is proportional to load current rather than absolute
 * battery voltage. That clarification is tracked in issue #25; until
 * confirmed, the helpers below assume the single-ended topology and the
 * docstring of ``bac_ads1113_read_battery_mV`` flags the assumption.
 */
#define BAC_ADS1113_BAT_DIV_R_TOP_OHM 90000
#define BAC_ADS1113_BAT_DIV_R_BOT_OHM 16000

#ifdef CONFIG_BAC_SENSOR_ADS1113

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
 * Reentrant: the conversion buffer and ADC sequence struct are
 * stack-local, so concurrent callers from different threads are safe.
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

/**
 * Convert a raw ADS1113 count into battery voltage in millivolts.
 *
 * Applies the R207/R208 divider on the BAT_VSNS net under the
 * single-ended interpretation (see file header). Pure integer math:
 * ``mV = (raw * (R_TOP + R_BOT)) / (R_BOT * <LSB_DIV>)``, simplified
 * to ``mV = (raw * 6625) / 16000`` for the documented values. The
 * intermediate product fits in int32 (max 32767 × 6625 ≈ 2.17e8).
 *
 * @param raw  Signed 16-bit ADC count.
 * @return Battery voltage in millivolts (signed, range ±13568 mV with
 *         the documented divider values).
 */
int32_t bac_ads1113_raw_to_battery_mV(int16_t raw);

/**
 * Sample the ADS1113 and return battery voltage in millivolts.
 *
 * Convenience wrapper around ``bac_ads1113_read_raw`` +
 * ``bac_ads1113_raw_to_battery_mV``. ASSUMES the ADS1113 inputs are
 * wired single-ended on the BAT_VSNS divider. If the inputs are
 * actually differential across the load switch (open question in
 * issue #25), the returned value is not a battery voltage and the
 * caller should switch to a current-derivation helper instead.
 *
 * @param out_mV  Pointer that receives the battery voltage in mV.
 *                Valid only when the function returns 0.
 * @return 0 on success, negative errno on failure (EINVAL for NULL
 *         out_mV, ENODEV if the device is not ready, or the errno
 *         returned by ``adc_read()``).
 */
int bac_ads1113_read_battery_mV(int32_t *out_mV);

#else /* !CONFIG_BAC_SENSOR_ADS1113 */

static inline int bac_ads1113_init(void)
{
	return 0;
}

static inline int bac_ads1113_read_raw(int16_t *out_raw)
{
	(void)out_raw;
	return -ENODEV;
}

static inline int32_t bac_ads1113_raw_to_uV(int16_t raw)
{
	(void)raw;
	return 0;
}

static inline int32_t bac_ads1113_raw_to_battery_mV(int16_t raw)
{
	(void)raw;
	return 0;
}

static inline int bac_ads1113_read_battery_mV(int32_t *out_mV)
{
	(void)out_mV;
	return -ENODEV;
}

#endif /* CONFIG_BAC_SENSOR_ADS1113 */

#endif /* BAC_SENSORS_ADS1113_H */
