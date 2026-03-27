/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file i2c_addrs.h
 * @brief I2C device addresses for the CM5 carrier board.
 *
 * LOCAL ONLY — bacBus v4r1 uses CAN exclusively for inter-node
 * communication.  I2C is used only for on-board sensors on the CM5
 * carrier board (INA260 current monitors and BNO086 IMU).
 *
 * These addresses must match the hardware pull-up/pull-down configuration
 * on the carrier board schematic. Verify against bac-hardware before use.
 *
 * All devices share I2C bus 1 on the CM5.
 */

#ifndef BAC_I2C_ADDRS_H
#define BAC_I2C_ADDRS_H

/* --- INA260 current/voltage/power monitors --- */
#define BAC_I2C_INA260_MAIN  0x40  /**< Main bus monitor (A0=GND, A1=GND) */
#define BAC_I2C_INA260_AUX   0x41  /**< Aux bus monitor  (A0=VS,  A1=GND) */

/* INA260 register addresses */
#define BAC_INA260_REG_CURRENT  0x01  /**< Current register (signed, 1.25 mA/LSB) */
#define BAC_INA260_REG_VOLTAGE  0x02  /**< Voltage register (1.25 mV/LSB)         */
#define BAC_INA260_REG_POWER    0x03  /**< Power register   (10 mW/LSB)           */

/* --- BNO086 IMU (orientation + temperature) --- */
#define BAC_I2C_BNO086       0x4A  /**< IMU (SA0=0, default I2C address)  */

#endif /* BAC_I2C_ADDRS_H */
