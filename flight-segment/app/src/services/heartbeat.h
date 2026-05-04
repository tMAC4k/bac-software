/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_HEARTBEAT_H
#define BAC_SERVICES_HEARTBEAT_H

#include <stdint.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>

/*
 * Heartbeat payload is `struct bac_heartbeat_msg` defined in
 * `shared/include/bac/msg_defs.h`. It is the single source of truth
 * shared between the MCU firmware and the SBC F Prime bridge; the
 * previous local `struct bac_heartbeat` (which carried `uptime_ms`)
 * was retired in #41 to remove the wire-level drift with the shared
 * `uptime_s` field. Uptime is now reported in seconds.
 */

/**
 * Callback invoked when a peer node is detected as lost.
 *
 * @param peer_addr CSP address of the lost node.
 * @param missed    Number of consecutive missed heartbeats.
 */
typedef void (*bac_heartbeat_loss_cb_t)(uint8_t peer_addr, uint32_t missed);

/**
 * Start the heartbeat TX thread (broadcasts at configured interval).
 */
void bac_heartbeat_tx_start(void);

/**
 * Start the heartbeat RX thread (monitors peer heartbeats).
 *
 * @param loss_cb Callback for peer loss events (may be NULL).
 */
void bac_heartbeat_rx_start(bac_heartbeat_loss_cb_t loss_cb);

/**
 * Get the current TX sequence number.
 */
uint32_t bac_heartbeat_get_seq(void);

/**
 * Get the count of heartbeat gaps detected on the RX side.
 */
uint32_t bac_heartbeat_get_rx_gaps(void);

/**
 * Callback invoked on each successful heartbeat reception.
 */
typedef void (*bac_heartbeat_rx_cb_t)(uint32_t seq);

/**
 * Register a callback for each received heartbeat.
 */
void bac_heartbeat_set_rx_cb(bac_heartbeat_rx_cb_t cb);

#endif /* BAC_SERVICES_HEARTBEAT_H */
