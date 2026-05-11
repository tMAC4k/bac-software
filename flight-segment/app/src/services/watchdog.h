/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_WATCHDOG_H
#define BAC_SERVICES_WATCHDOG_H

/**
 * Start the external hardware watchdog kick service.
 *
 * Spawns a dedicated Zephyr thread that toggles the `wdi_ext` GPIO
 * (PC13 on the EPS board) at a sub-2.5 s period to keep the
 * TPS3813K33 supervisor from asserting RESET. The supervisor is
 * edge-triggered, so a simple toggle on each cycle is sufficient.
 *
 * The thread runs at higher priority than typical application
 * threads to avoid being starved by busy services. It is the
 * caller's responsibility to invoke this early in boot, before
 * any potentially long-running initialisation, so the first WDI
 * edge lands within the watchdog timeout window.
 *
 * When `CONFIG_BAC_WATCHDOG_EXT` is disabled the helper resolves
 * to a `static inline` no-op at compile time, so callers (e.g.
 * main.c) do not need their own `#ifdef` guard around the call
 * site. On boards without a `wdi_ext` node label the build fails
 * at compile time when the symbol is enabled.
 */
#ifdef CONFIG_BAC_WATCHDOG_EXT
void bac_watchdog_start(void);
#else
static inline void bac_watchdog_start(void)
{
}
#endif

#endif /* BAC_SERVICES_WATCHDOG_H */
