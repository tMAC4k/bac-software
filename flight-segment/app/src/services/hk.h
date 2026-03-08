/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_HK_H
#define BAC_SERVICES_HK_H

#include <stdint.h>
#include <zephyr/toolchain.h>

/** CSP port for housekeeping service (SDD-001 §5). */
#define BAC_CSP_PORT_HK 11

/** GNSS fix status. */
enum bac_gnss_fix {
	BAC_GNSS_NO_FIX = 0,
	BAC_GNSS_FIX_3D = 3,
};

/**
 * MCU housekeeping packet — mock of SDD-001 Appendix A MCU-1 params.
 *
 * Total size: 64 bytes (forces CSP fragmentation over CAN).
 * Fields ordered by descending alignment to avoid unaligned access.
 *
 * Fields:
 *   gnss_lat       f64   8   GNSS latitude (degrees) — mock
 *   gnss_lon       f64   8   GNSS longitude (degrees) — mock
 *   mcu_temp       f32   4   MCU temperature (deg C)
 *   uptime         u32   4   System uptime (seconds)
 *   gnss_alt       f32   4   GNSS altitude (m) — mock
 *   bus_voltage    f32   4   Bus voltage INA260 (V)
 *   bus_current    f32   4   Bus current INA260 (A)
 *   rtc_time       u32   4   RTC time (UNIX epoch)
 *   imu_quat       4xf32 16  IMU quaternion (w,x,y,z)
 *   can_errors     u16   2   CAN bus error count
 *   fram_usage     u16   2   FRAM usage (bytes)
 *   node_state     u8    1   Operating mode enum
 *   gnss_fix       u8    1   GNSS fix status enum
 *   _pad           u8[2] 2   Padding to 64 bytes
 *   ---
 *   Total:               64
 */
struct bac_hk_packet {
	double gnss_lat;
	double gnss_lon;
	float mcu_temp;
	uint32_t uptime;
	float gnss_alt;
	float bus_voltage;
	float bus_current;
	uint32_t rtc_time;
	float imu_quat[4];
	uint16_t can_errors;
	uint16_t fram_usage;
	uint8_t node_state;
	uint8_t gnss_fix;
	uint8_t _pad[2];
} __packed;

/* Compile-time size check */
_Static_assert(sizeof(struct bac_hk_packet) == 64, "HK packet must be exactly 64 bytes");

/**
 * Fill an HK packet with mock sensor data.
 *
 * @param pkt Pointer to HK packet to fill.
 */
void bac_hk_fill_mock(struct bac_hk_packet *pkt);

/**
 * Start HK server — listens for requests on CSP port 11
 * and replies with current HK data.
 */
void bac_hk_server_start(void);

/**
 * Request HK data from a peer node.
 *
 * @param peer_addr CSP address of the peer.
 * @param out       Buffer to receive the HK packet.
 * @param timeout_ms Timeout in milliseconds.
 * @return 0 on success, negative errno on failure.
 */
int bac_hk_request(uint8_t peer_addr, struct bac_hk_packet *out, uint32_t timeout_ms);

#endif /* BAC_SERVICES_HK_H */
