/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_HK_H
#define BAC_SERVICES_HK_H

#include <stdint.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>

/**
 * Housekeeping service for the BAC flight segment.
 *
 * The on-the-wire HK packet is `struct bac_mcu_hk_pkt` defined in
 * `shared/include/bac/msg_defs.h`. That struct uses integer fixed-point
 * (mV / mA / mC / udeg / mm / Q14) so it has a single byte-exact layout
 * shared between the MCU firmware and the SBC F Prime bridge.
 *
 * Sensor read failures are not signalled in the HK packet itself; they
 * are reported via `bac_fdir_alert` on `BAC_PORT_FDIR`. A per-field
 * trustworthiness block (stale + out-of-range bits) is tracked
 * separately in #27 / status block proposal.
 */

/**
 * Fill an HK packet with sensor data.
 *
 * Reads real sensors where the corresponding Kconfig is enabled (e.g.
 * `CONFIG_BAC_SENSOR_TMP1075` for `mcu_temp_mC`, `CONFIG_BAC_SENSOR_INA219`
 * for the 3.3 V rail). Fields without a driver yet (GNSS, IMU, etc.) are
 * populated with deterministic placeholder values until the corresponding
 * driver lands.
 *
 * Sensor read failures keep the previous in-packet value (zero on the first
 * fill) and emit a LOG_WRN. The status-block bits proposed in #27 will give
 * an in-band stale/OOR signal once that lands.
 *
 * @param pkt Pointer to HK packet to fill.
 */
void bac_hk_fill(struct bac_mcu_hk_pkt *pkt);

/**
 * Start HK server — listens for requests on BAC_PORT_HK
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
int bac_hk_request(uint8_t peer_addr, struct bac_mcu_hk_pkt *out, uint32_t timeout_ms);

#endif /* BAC_SERVICES_HK_H */
