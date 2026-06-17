/* SPDX-License-Identifier: Apache-2.0 */
/*
 * No-op libsocketcan shim. CAN interface configuration (bitrate, up/down) is
 * owned by the OS on the BAC CM5 image (systemd-networkd). See libsocketcan.h.
 */
#include "libsocketcan.h"

int can_do_start(const char *name)
{
	(void)name;
	return 0;
}

int can_do_stop(const char *name)
{
	(void)name;
	return 0;
}

int can_set_bitrate(const char *name, unsigned int bitrate)
{
	(void)name;
	(void)bitrate;
	return 0;
}

int can_set_restart_ms(const char *name, unsigned int restart_ms)
{
	(void)name;
	(void)restart_ms;
	return 0;
}
