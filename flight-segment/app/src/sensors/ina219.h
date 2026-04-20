/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SENSORS_INA219_H
#define BAC_SENSORS_INA219_H

#include <stdint.h>

/**
 * Power rails monitored by the EPS INA219 sensors.
 *
 * The enum order must match the `rail_dev[]` lookup table in ina219.c.
 * Each rail corresponds to a distinct INA219 instance on I2C2:
 *   - BAC_RAIL_3V3 at 0x40 (regulated 3.3 V main)
 *   - BAC_RAIL_BAT at 0x42 (raw battery voltage)
 *   - BAC_RAIL_5V  at 0x45 (regulated 5 V main)
 */
enum bac_ina219_rail {
	BAC_RAIL_3V3 = 0,
	BAC_RAIL_BAT = 1,
	BAC_RAIL_5V  = 2,
	BAC_RAIL_COUNT
};

/**
 * Aggregated reading from one INA219 sensor.
 *
 * Current is signed because the INA219 returns a 15-bit two's complement
 * value, so reverse current flow (e.g. charging vs discharging on the
 * battery rail) is captured. Bus voltage and power are always non-negative
 * on this hardware, so unsigned is sufficient.
 */
struct bac_ina219_reading {
	uint16_t bus_mV;      /**< Bus voltage in millivolts                */
	int16_t  current_mA;  /**< Current in milliamps (sign = direction)  */
	uint16_t power_mW;    /**< Power in milliwatts                      */
};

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

#endif /* BAC_SENSORS_INA219_H */
