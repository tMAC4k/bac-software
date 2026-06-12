/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file msg_defs.h
 * @brief Common message structures shared between MCU firmware and SBC.
 *
 * All structs in this file are packed and use fixed-width types to ensure
 * identical layout on ARM Cortex-M4 (MCU) and ARM Cortex-A76 (SBC).
 *
 * Integer fixed-point units are used throughout (millivolts, milliamps, etc.)
 * to avoid floating-point representation issues across architectures.
 */

#ifndef BAC_MSG_DEFS_H
#define BAC_MSG_DEFS_H

#include <stdint.h>
#include <assert.h>  /* static_assert: C11 macro / C++ keyword */

/* ------------------------------------------------------------------ */
/*  Enumerations                                                      */
/* ------------------------------------------------------------------ */

/** Node operating states. */
enum bac_node_state {
	BAC_STATE_BOOT    = 0,  /**< Initial boot / self-test            */
	BAC_STATE_NOMINAL = 1,  /**< Normal operation                    */
	BAC_STATE_SAFE    = 2,  /**< Safe mode (reduced function)        */
	BAC_STATE_ERROR   = 3,  /**< Unrecoverable error detected        */
};

/** GNSS fix status. */
enum bac_gnss_fix {
	BAC_GNSS_NO_FIX = 0,
	BAC_GNSS_FIX_2D = 2,
	BAC_GNSS_FIX_3D = 3,
};

/** FDIR alert severity levels. */
enum bac_fdir_severity {
	BAC_FDIR_INFO     = 0,  /**< Informational                      */
	BAC_FDIR_WARNING  = 1,  /**< Warning — degraded but functional   */
	BAC_FDIR_ERROR    = 2,  /**< Error — action required             */
	BAC_FDIR_CRITICAL = 3,  /**< Critical — immediate intervention   */
};

/** Time source identifiers. */
enum bac_time_source {
	BAC_TIME_RTC  = 0,      /**< On-board RTC                        */
	BAC_TIME_GNSS = 1,      /**< GNSS-derived time                   */
	BAC_TIME_GND  = 2,      /**< Ground-uploaded time                */
};

/** Power alert types. */
enum bac_pwr_alert_type {
	BAC_PWR_UNDER_VOLTAGE = 0,
	BAC_PWR_OVER_VOLTAGE  = 1,
	BAC_PWR_OVER_CURRENT  = 2,
	BAC_PWR_OVER_TEMP     = 3,
};

/** Power rail identifiers (bacBus v4r2). */
enum bac_pwr_rail {
	BAC_RAIL_3V3_MAIN = 0,  /**< Regulated 3.3 V (pins 24–29)       */
	BAC_RAIL_3V3_AUX  = 1,  /**< Always-on auxiliary 3.3 V (pin 35)  */
	BAC_RAIL_VBAT     = 2,  /**< Raw battery voltage (pins 38–41)    */
	BAC_RAIL_5V_MAIN  = 3,  /**< Regulated 5 V (pins 64–67)          */
};

/* ------------------------------------------------------------------ */
/*  Heartbeat (BAC_PORT_HEARTBEAT — 11 bytes)                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Heartbeat payload (11 bytes).
 *
 * Sent periodically by each node to announce liveness.
 * Defined in TN-001 §5.3.2.
 */
struct __attribute__((packed)) bac_heartbeat_msg {
	uint8_t  node_state;   /**< FSM state of the sending node              */
	uint16_t error_count;  /**< Cumulative error counter                   */
	uint32_t uptime_s;     /**< Seconds since last boot                    */
	uint32_t seq;          /**< Monotonic sequence number                  */
};

static_assert(sizeof(struct bac_heartbeat_msg) == 11, "bac_heartbeat_msg must be exactly 11 bytes (TN-001 §5.3.2 wire format)");

/* ------------------------------------------------------------------ */
/*  Housekeeping — basic (BAC_PORT_HK — 24 bytes)                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Basic housekeeping telemetry packet (24 bytes).
 *
 * Lightweight HK for quick status polling. All MCU nodes support this.
 */
struct __attribute__((packed)) bac_hk_tlm {
	uint32_t uptime_s;     /**< Node uptime in seconds                     */
	uint16_t error_count;  /**< Cumulative error counter                   */
	int16_t  temp_mC;      /**< Board temperature in milli-Celsius         */
	uint16_t vbus_mV;      /**< Bus voltage in millivolts                  */
	uint16_t ibus_mA;      /**< Bus current in milliamps                   */
	uint32_t can_tx_count; /**< CAN frames transmitted                     */
	uint32_t can_rx_count; /**< CAN frames received                        */
	uint32_t can_err;      /**< CAN error counter                          */
};

/* ------------------------------------------------------------------ */
/*  Housekeeping — full MCU packet (BAC_PORT_HK — 64 bytes)           */
/* ------------------------------------------------------------------ */

/**
 * @brief Full MCU housekeeping packet (64 bytes).
 *
 * Comprehensive HK including GNSS, IMU, power, and subsystem status.
 * Forces CSP fragmentation over CAN (CFP v2, ~9 CAN frames at 8-byte MTU).
 *
 * Fields ordered by descending alignment for efficient packed access.
 * All floating-point values from sensors are converted to integer
 * fixed-point on the MCU side before transmission.
 */
struct __attribute__((packed)) bac_mcu_hk_pkt {
	/* Timing (8 bytes) */
	uint32_t uptime_s;      /**< Seconds since boot                       */
	uint32_t rtc_epoch;     /**< UNIX epoch from RTC                      */

	/* Power — INA219 (6 bytes) */
	uint16_t vbus_mV;       /**< Bus voltage in millivolts                */
	int16_t  ibus_mA;       /**< Bus current in milliamps (signed: reverse current on charging) */
	uint16_t power_mW;      /**< Bus power in milliwatts                  */

	/* Temperature (4 bytes) */
	int16_t  mcu_temp_mC;   /**< MCU temperature in milli-Celsius         */
	int16_t  imu_temp_mC;   /**< IMU temperature in milli-Celsius         */

	/* GNSS (12 bytes) */
	int32_t  gnss_lat_udeg; /**< Latitude in microdegrees                 */
	int32_t  gnss_lon_udeg; /**< Longitude in microdegrees                */
	int32_t  gnss_alt_mm;   /**< Altitude in millimeters                  */

	/* IMU — BNO086 quaternion, Q14 fixed-point (8 bytes) */
	int16_t  imu_quat_w;    /**< Quaternion W component (Q14)             */
	int16_t  imu_quat_x;    /**< Quaternion X component (Q14)             */
	int16_t  imu_quat_y;    /**< Quaternion Y component (Q14)             */
	int16_t  imu_quat_z;    /**< Quaternion Z component (Q14)             */

	/* CAN bus statistics (10 bytes) */
	uint32_t can_tx_count;  /**< CAN frames transmitted                   */
	uint32_t can_rx_count;  /**< CAN frames received                      */
	uint16_t can_err_count; /**< CAN error counter                        */

	/* Subsystem status (8 bytes) */
	uint16_t error_count;   /**< Cumulative error counter                 */
	uint16_t fram_usage;    /**< FRAM usage in bytes                      */
	uint8_t  node_state;    /**< Operating mode (enum bac_node_state)     */
	uint8_t  gnss_fix;      /**< GNSS fix status (enum bac_gnss_fix)      */
	uint16_t seq;           /**< Monotonic sequence number                */

	/* Padding (8 bytes) */
	uint8_t  _reserved[8];  /**< Reserved for future use — pad to 64      */
};

static_assert(sizeof(struct bac_mcu_hk_pkt) == 64, "bac_mcu_hk_pkt must be exactly 64 bytes (forces CSP fragmentation over CAN)");

/* ------------------------------------------------------------------ */
/*  FDIR alert (BAC_PORT_FDIR — 12 bytes)                             */
/* ------------------------------------------------------------------ */

/**
 * @brief FDIR anomaly alert message (12 bytes).
 *
 * Sent by any node when an anomaly is detected. The SBC logs
 * these and may trigger autonomous safing actions.
 */
struct __attribute__((packed)) bac_fdir_alert {
	uint8_t  severity;     /**< Alert level (enum bac_fdir_severity)      */
	uint8_t  subsystem;    /**< Originating subsystem identifier          */
	uint16_t error_code;   /**< Error identifier                          */
	uint32_t timestamp_s;  /**< Seconds since boot                        */
	uint32_t context;      /**< Error-specific context value              */
};

/* ------------------------------------------------------------------ */
/*  Time distribution (BAC_PORT_TIME — 10 bytes)                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Time distribution message (10 bytes).
 *
 * Broadcast by the SBC to synchronize time across MCU nodes.
 */
struct __attribute__((packed)) bac_time_msg {
	uint32_t epoch;        /**< UNIX epoch seconds                        */
	uint32_t subsec_us;    /**< Sub-second microseconds                   */
	uint8_t  source;       /**< Time source (enum bac_time_source)        */
	uint8_t  accuracy;     /**< Estimated accuracy class (0 = best)       */
};

/* ------------------------------------------------------------------ */
/*  Power alert (BAC_PORT_PWR_ALERT — 10 bytes)                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Power alert notification (10 bytes).
 *
 * Sent by EPS node when a power rail exceeds configured thresholds.
 */
struct __attribute__((packed)) bac_pwr_alert {
	uint8_t  alert_type;   /**< Alert type (enum bac_pwr_alert_type)      */
	uint8_t  rail_id;      /**< Power rail (enum bac_pwr_rail)             */
	uint16_t measured_mV;  /**< Measured voltage in millivolts             */
	uint16_t threshold_mV; /**< Configured threshold in millivolts         */
	uint32_t timestamp_s;  /**< Seconds since boot                        */
};

/* ------------------------------------------------------------------ */
/*  Telecommand (BAC_PORT_CMD — 20 bytes)                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Telecommand message (20 bytes).
 *
 * Forwarded by SBC (from ground uplink) to target MCU nodes.
 */
struct __attribute__((packed)) bac_cmd_msg {
	uint8_t  cmd_id;       /**< Command identifier                        */
	uint8_t  target_node;  /**< Target CSP node address                   */
	uint16_t seq;          /**< Command sequence number                   */
	uint8_t  payload[16];  /**< Command-specific payload                  */
};

#endif /* BAC_MSG_DEFS_H */
