/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_HEARTBEAT_H
#define BAC_SERVICES_HEARTBEAT_H

#include <stdint.h>
#include <zephyr/toolchain.h>

/** CSP port for heartbeat service (SDD-001 §5). */
#define BAC_CSP_PORT_HEARTBEAT 8

/** Node operating state (SDD-001 §4). */
enum bac_node_state {
	BAC_NODE_NOMINAL = 1,
};

/** Heartbeat payload — broadcast periodically by each node. */
struct bac_heartbeat {
	uint8_t  node_state;    /* enum bac_node_state */
	uint16_t error_count;   /* Cumulative error counter */
	uint32_t uptime_ms;     /* Milliseconds since boot */
	uint32_t seq;           /* Sequence number */
} __packed;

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

#endif /* BAC_SERVICES_HEARTBEAT_H */
