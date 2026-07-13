/* SPDX-License-Identifier: Apache-2.0 */
/*
 * Minimal libsocketcan shim for the BAC SBC aarch64 cross-build.
 *
 * libcsp's can_socketcan.c calls a few libsocketcan helpers to set the CAN
 * bitrate and bring the interface up. On the BAC CM5 image the can0 interface
 * is configured and brought up by the OS (systemd-networkd), so these helpers
 * are no-ops here. This lets the SocketCAN driver link without cross-building
 * the full libsocketcan dependency for aarch64. The actual CAN send/receive
 * path (raw SocketCAN sockets) is unaffected and fully functional.
 */
#ifndef BAC_LIBSOCKETCAN_SHIM_H
#define BAC_LIBSOCKETCAN_SHIM_H

int can_do_start(const char *name);
int can_do_stop(const char *name);
int can_set_bitrate(const char *name, unsigned int bitrate);
int can_set_restart_ms(const char *name, unsigned int restart_ms);

#endif /* BAC_LIBSOCKETCAN_SHIM_H */
