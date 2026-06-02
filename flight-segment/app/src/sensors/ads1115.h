/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_ADS1115_H
#define BAC_SENSORS_ADS1115_H

#include <errno.h>
#include <stdint.h>

/**
 * On-board ADS1115 16-bit ΣΔ ADC wrapper (EPS I2C1 @ 0x48).
 *
 * The ADS1115 supersedes the ADS1113 originally specified on the EPS Main
 * Board v2r3. The two parts are pin-compatible and share the ADS111x
 * register map, but the ADS1115 adds an internal MUX exposing four
 * single-ended channels (AIN0–AIN3 vs GND) and four differential pairs
 * (AIN0-AIN1, AIN0-AIN3, AIN1-AIN3, AIN2-AIN3). The ADS1113 is
 * effectively a fixed-MUX subset (AIN0-AIN1 differential only).
 *
 * The chip swap is tracked in two places:
 *   - ``bac-hardware/eps/main-board#41`` documents the manual rework on
 *     the v2r3 sample boards (U202 desolder, ADS1115 reflow) and the
 *     ADS1115 spec change for v2r4.
 *   - ``bac-software#25`` agreed the firmware-side migration plan: this
 *     PR is plan step 2, replacing the driver and exposing the four
 *     single-ended inputs while keeping the v2r3 R207/R208 divider
 *     constants intact (those flip to 100k/5k1 in plan step 3 once
 *     v2r4 boards exist).
 *
 * The wrapper configures the default ±2.048 V full-scale range
 * (gain = 1) on every channel, which yields a 62.5 µV LSB across the
 * 16-bit signed output range, matching the ADS1113 behaviour.
 *
 * When ``CONFIG_BAC_SENSOR_ADS1115`` is disabled the helpers resolve
 * to ``static inline`` no-ops at compile time, so callers do not need
 * their own ``#ifdef`` guards. This mirrors the pattern established by
 * the watchdog, fdir, INA219 and TMP1075 helpers.
 */

/** Exact LSB of the ±2.048 V range, in nanovolts (62.5 µV = 62500 nV). */
#define BAC_ADS1115_LSB_NV 62500

/**
 * Battery-voltage divider on the EPS Main Board v2r3.
 *
 * R207 (top, 90 kΩ 1%) and R208 (bottom, 16 kΩ 1%) form a divider on
 * the BAT_VSNS net feeding the ADS input. Values extracted from
 * ``bac-hardware/eps/main-board/kicad10/battery-pack.kicad_sch`` (v2r3).
 *
 * Conversion (single-ended interpretation, AIN <bat> = BAT_VSNS):
 *   V_BAT = V_ADC × (R207 + R208) / R208
 *   V_BAT_mV = raw × LSB_uV × (R207 + R208) / (R208 × 1000)
 *            = raw × 62.5 × 106 / 16000
 *            = raw × 6625 / 16000   (~0.414 mV per count)
 *
 * TODO(#25 plan step 3): when v2r4 boards land, the divider changes to
 * 100 kΩ / 5.1 kΩ (ratio 105.1 / 5.1 ≈ 20.6). The constants below and
 * the integer collapse in ``bac_ads1115_raw_to_battery_mV`` need to
 * flip in lock-step. Behaviour-only change, no API churn.
 */
#define BAC_ADS1115_BAT_DIV_R_TOP_OHM 90000
#define BAC_ADS1115_BAT_DIV_R_BOT_OHM 16000

/**
 * Single-ended channel selectors.
 *
 * The values match the Zephyr ADC ``channel_id`` we use during
 * ``adc_channel_setup`` for each input, so the enum doubles as both
 * a logical identifier and the index into the driver's channel
 * configuration table.
 */
enum bac_ads1115_channel {
	BAC_ADS1115_AIN0 = 0, /**< AIN0 vs GND */
	BAC_ADS1115_AIN1 = 1, /**< AIN1 vs GND */
	BAC_ADS1115_AIN2 = 2, /**< AIN2 vs GND */
	BAC_ADS1115_AIN3 = 3, /**< AIN3 vs GND */
	BAC_ADS1115_AIN_COUNT
};

#ifdef CONFIG_BAC_SENSOR_ADS1115

/**
 * Configure all four ADS1115 single-ended channels.
 *
 * Must be called once before any ``bac_ads1115_read_*`` call. Each
 * channel is set up with ±2.048 V FSR (gain = 1) and 16-bit
 * resolution. The data rate stays at the chip default (128 SPS).
 * Safe to call multiple times.
 *
 * @return 0 on success, negative errno on failure (``-ENODEV`` if the
 *         device is not ready, or the errno returned by the underlying
 *         ``adc_channel_setup`` for the first failing channel).
 */
int bac_ads1115_init(void);

/**
 * Read one single-ended sample from the requested AIN pin.
 *
 * Reentrant: the conversion buffer and ADC sequence struct are
 * stack-local, so concurrent callers from different threads are safe.
 * The Zephyr ADC driver serialises hardware access at the device
 * level, so concurrent reads of different channels do not collide
 * on the I²C transaction.
 *
 * @param ch       Channel to sample (``enum bac_ads1115_channel``).
 * @param out_raw  Pointer that receives the signed 16-bit conversion
 *                 result. Valid only when the function returns 0.
 * @return 0 on success, negative errno on failure (``-EINVAL`` for
 *         NULL or out-of-range arguments, ``-ENODEV`` if the device
 *         is not ready, or the errno returned by ``adc_read``).
 */
int bac_ads1115_read_raw(enum bac_ads1115_channel ch, int16_t *out_raw);

/**
 * Convert a raw ADS1115 count into microvolts.
 *
 * LSB = 62.5 µV. The implementation uses ``(raw * 125) / 2`` to keep
 * integer math while preserving the half-LSB precision.
 *
 * @param raw  Signed 16-bit ADC count.
 * @return Voltage in microvolts (signed, range ±2 048 000 µV).
 */
int32_t bac_ads1115_raw_to_uV(int16_t raw);

/**
 * Convert a raw ADS1115 count into battery voltage in millivolts.
 *
 * Applies the v2r3 R207/R208 divider. Pure integer math:
 *   ``mV = (raw * 6625) / 16000``
 * yielding ~0.414 mV per count. Intermediate product fits in int32
 * (max 32767 × 6625 ≈ 2.17 × 10^8).
 *
 * @param raw  Signed 16-bit ADC count from the AIN configured by
 *             ``CONFIG_BAC_ADS1115_BAT_CHANNEL``.
 * @return Battery voltage in millivolts (signed, range ±13 568 mV).
 */
int32_t bac_ads1115_raw_to_battery_mV(int16_t raw);

/**
 * Sample the configured battery-voltage AIN and return millivolts.
 *
 * Convenience wrapper around ``bac_ads1115_read_raw`` +
 * ``bac_ads1115_raw_to_battery_mV``. Uses
 * ``CONFIG_BAC_ADS1115_BAT_CHANNEL`` (default ``BAC_ADS1115_AIN0``)
 * to pick the input pin so the same firmware image works on v2r3
 * (BAT_VSNS routed to AIN0 per the manual ADS1115 swap) and on any
 * future board variant with different routing.
 *
 * @param out_mV  Pointer that receives the battery voltage in mV.
 *                Valid only when the function returns 0.
 * @return 0 on success, negative errno on failure (``-EINVAL`` for
 *         NULL ``out_mV``, ``-ENODEV`` if the device is not ready,
 *         or the errno returned by ``adc_read``).
 */
int bac_ads1115_read_battery_mV(int32_t *out_mV);

#else /* !CONFIG_BAC_SENSOR_ADS1115 */

static inline int bac_ads1115_init(void)
{
	return 0;
}

static inline int bac_ads1115_read_raw(enum bac_ads1115_channel ch, int16_t *out_raw)
{
	(void)ch;
	(void)out_raw;
	return -ENODEV;
}

static inline int32_t bac_ads1115_raw_to_uV(int16_t raw)
{
	(void)raw;
	return 0;
}

static inline int32_t bac_ads1115_raw_to_battery_mV(int16_t raw)
{
	(void)raw;
	return 0;
}

static inline int bac_ads1115_read_battery_mV(int32_t *out_mV)
{
	(void)out_mV;
	return -ENODEV;
}

#endif /* CONFIG_BAC_SENSOR_ADS1115 */

#endif /* BAC_SENSORS_ADS1115_H */
