/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_SYNC_H
#define BAC_SERVICES_SYNC_H

/**
 * Start the SYNC listener on BAC_PORT_SYNC. When the SBC broadcasts a sync
 * (measurement trigger), the node publishes a fresh HK snapshot so its
 * telemetry is time-aligned with the other nodes. Called from bring-up.
 */
void bac_sync_server_start(void);

#endif /* BAC_SERVICES_SYNC_H */
