/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_FDIR_H
#define BAC_SERVICES_FDIR_H

#include <stdint.h>

#include <bac/msg_defs.h>

/**
 * Send an FDIR anomaly alert to the SBC.
 *
 * Wraps `bac_fdir_alert` (12 bytes, defined in `shared/include/bac/msg_defs.h`)
 * and delivers it to the SBC node (`BAC_NODE_SBC`) on `BAC_PORT_FDIR`.
 * The `timestamp_s` field is filled in here from `k_uptime_get_32()`;
 * callers only provide the four payload fields.
 *
 * Non-blocking: the connect attempt uses a zero timeout, so a stuck
 * routing layer or an offline SBC never wedges the caller. A failed
 * send is logged and dropped, never retried — alerts are diagnostic
 * notifications, not commands, and the operator-side payoff requires
 * the SBC `CspBridge::handleFdirAlert` to be live anyway.
 *
 * Thread-safe: relies on libcsp's intrinsic thread-safety on
 * `csp_buffer_get` / `csp_connect` / `csp_send`. Safe to call from
 * any application thread, ISR-unsafe (uses CSP which sleeps).
 *
 * When `CONFIG_BAC_FDIR` is disabled the helper resolves to a
 * `static inline` no-op at compile time, so callers do not need
 * their own `#ifdef` guard around the call site.
 *
 * @param severity   Alert level (enum bac_fdir_severity).
 * @param subsystem  Originating subsystem identifier. Per-subsystem
 *                   enums are intentionally not defined upfront; each
 *                   call site picks its own constant.
 * @param error_code Error identifier. Same convention as `subsystem`.
 * @param context    Error-specific context value (rail id, register
 *                   address, last error code from the driver, etc.).
 */
#ifdef CONFIG_BAC_FDIR
void bac_fdir_send(enum bac_fdir_severity severity, uint8_t subsystem, uint16_t error_code,
		   uint32_t context);
#else
static inline void bac_fdir_send(enum bac_fdir_severity severity, uint8_t subsystem,
				 uint16_t error_code, uint32_t context)
{
	(void)severity;
	(void)subsystem;
	(void)error_code;
	(void)context;
}
#endif

#endif /* BAC_SERVICES_FDIR_H */
