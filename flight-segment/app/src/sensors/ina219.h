/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_INA219_H
#define BAC_SENSORS_INA219_H

#include <errno.h>
#include <stdint.h>

/**
 * On-board INA219 power-rail monitor wrappers (EPS I2C2).
 *
 * When `CONFIG_BAC_SENSOR_INA219` is disabled the read helper resolves
 * to a `static inline` no-op returning `-ENODEV` at compile time, so
 * callers (e.g. hk.c) do not need their own `#ifdef` guard around the
 * call site. The enum, the reading struct and the BAC_INA219_OOR_*
 * flags stay unconditional so headers that just need the types compile
 * regardless of the Kconfig setting. This mirrors the pattern
 * established by the watchdog, fdir and ADS1113 helpers.
 */

/**
 * Power rails monitored by the EPS INA219 sensors.
 *
 * The enum order must match the `rail_dev[]` lookup table in ina219.c.
 * Each rail corresponds to a distinct INA219 instance on I2C2:
 *   - BAC_INA219_RAIL_3V3 at 0x40 (regulator module, 3.3 V main)
 *   - BAC_INA219_RAIL_CHG at 0x42 (charger module input current)
 *   - BAC_INA219_RAIL_5V  at 0x45 (regulator module, 5 V main)
 *
 * Note: the 0x42 INA219 (U401) lives on the charger module and senses
 * the current flowing from the charger into VBAT, not the raw battery
 * voltage. Battery voltage is measured via the ADS1113 (I2C1 @ 0x48)
 * with the R207/R208 divider on the battery-pack sheet — see the
 * EPS Main Board README §10.2 and §11.2.
 */
enum bac_ina219_rail {
	BAC_INA219_RAIL_3V3 = 0,
	BAC_INA219_RAIL_CHG = 1,
	BAC_INA219_RAIL_5V = 2,
	BAC_INA219_RAIL_COUNT
};

/**
 * Out-of-range flags for `bac_ina219_reading::status_bits`.
 *
 * Set before clamping when the raw sensor value exceeds the dynamic
 * range of the corresponding fixed-point field. Ground software can
 * use these to distinguish "rail at maximum legitimate load" from
 * "rail in fault, reading clipped". A SBC-side bridge can map each
 * bit to an F Prime EVR (e.g. INA219_CurrentSaturated, WARNING_HI).
 */
#define BAC_INA219_OOR_VBUS_HI (1u << 0) /**< Bus voltage saturated high       */
#define BAC_INA219_OOR_IBUS_HI (1u << 1) /**< Bus current saturated positive   */
#define BAC_INA219_OOR_IBUS_LO (1u << 2) /**< Bus current saturated negative   */
#define BAC_INA219_OOR_PWR_HI  (1u << 3) /**< Power saturated high             */

/**
 * Aggregated reading from one INA219 sensor.
 *
 * Current is signed because the INA219 returns a 15-bit two's complement
 * value, so reverse current flow (e.g. charging vs discharging on the
 * battery rail) is captured. Bus voltage and power are always non-negative
 * on this hardware, so unsigned is sufficient.
 *
 * `status_bits` carries out-of-range markers (BAC_INA219_OOR_*) set by the
 * driver before clamping; downstream consumers can detect saturation that
 * would otherwise be invisible after the cast. Stale-value handling is
 * deferred to the HK packet redesign tracked in #27.
 */
struct bac_ina219_reading {
	/* cppcheck-suppress unusedStructMember ; populated in ina219.c, read in hk.c */
	uint16_t bus_mV; /**< Bus voltage in millivolts                */
	/* cppcheck-suppress unusedStructMember ; populated in ina219.c, read in hk.c */
	int16_t current_mA; /**< Current in milliamps (sign = direction)  */
	/* cppcheck-suppress unusedStructMember ; populated in ina219.c, reserved for hk.c */
	uint16_t power_mW; /**< Power in milliwatts                      */
	/* cppcheck-suppress unusedStructMember ; surfaced via ground bridge per #27 */
	uint8_t status_bits; /**< Out-of-range flags (BAC_INA219_OOR_*)    */
};

#ifdef CONFIG_BAC_SENSOR_INA219

/**
 * Read all three INA219 channels (voltage, current, power) in a single
 * sample and return the result in integer fixed-point units.
 *
 * @param rail  Power rail to read (enum bac_ina219_rail).
 * @param out   Pointer to a `bac_ina219_reading` that receives the sample.
 *              Valid only when the function returns 0.
 * @return 0 on success, negative errno on failure (EINVAL for bad arguments,
 *         ENODEV if the underlying device is not ready, or the errno
 *         returned by the Zephyr sensor API on fetch/get failure).
 */
int bac_ina219_read(enum bac_ina219_rail rail, struct bac_ina219_reading *out);

#else /* !CONFIG_BAC_SENSOR_INA219 */

static inline int bac_ina219_read(enum bac_ina219_rail rail, struct bac_ina219_reading *out)
{
	(void)rail;
	(void)out;
	return -ENODEV;
}

#endif /* CONFIG_BAC_SENSOR_INA219 */

#endif /* BAC_SENSORS_INA219_H */
