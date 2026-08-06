/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_TIMEKEEP_H
#define BAC_SERVICES_TIMEKEEP_H

#include <errno.h>
#include <stdint.h>

/**
 * MCU timekeeping: the STM32 RTC plus a time-distribution listener on
 * BAC_PORT_TIME. Boards with RTC backup power retain the value across resets.
 *
 * When CONFIG_BAC_TIME is disabled the helpers resolve to no-ops so callers
 * (e.g. the HK builder, shared with non-EPS test builds) need no #ifdef guard.
 */
#if defined(CONFIG_BAC_TIME)

/** @return the RTC time as a UNIX epoch (seconds), or 0 if unset/unavailable. */
uint32_t bac_time_get_epoch(void);

/** Set the RTC from a UNIX epoch. @return 0 on success, negative errno. */
int bac_time_set_epoch(uint32_t epoch);

/** Start the CSP listener on BAC_PORT_TIME that sets the RTC from the SBC. */
void bac_time_server_start(void);

#else

static inline uint32_t bac_time_get_epoch(void)
{
	return 0U;
}

static inline int bac_time_set_epoch(uint32_t epoch)
{
	(void)epoch;
	return -ENODEV;
}

static inline void bac_time_server_start(void)
{
}

#endif /* CONFIG_BAC_TIME */

#endif /* BAC_SERVICES_TIMEKEEP_H */
