/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_PWR_ALERT_H
#define BAC_SERVICES_PWR_ALERT_H

/**
 * Evaluate the EPS power thresholds once and emit a bac_pwr_alert to the SBC
 * (CSP port BAC_PORT_PWR_ALERT) for any limit newly crossed.
 *
 * Reads the regulated rails (INA219 3V3 / 5V), the battery voltage (ADS1115)
 * and the LDO temperature (TMP1075), and compares them against the
 * CONFIG_BAC_PWR_* thresholds. Edge-triggered: an alert is sent once when a
 * condition becomes active and is re-armed when it clears, so a sustained
 * fault does not spam the bus. Notification only; protection is handled by the
 * hardware UVLO/OCP and the rail-monitor safing.
 *
 * Intended to be called periodically from the rail-health monitor. Resolves to
 * a no-op when CONFIG_BAC_PWR_ALERT is disabled.
 */
#if defined(CONFIG_BAC_PWR_ALERT)

void bac_pwr_alert_check(void);

#else

static inline void bac_pwr_alert_check(void)
{
}

#endif /* CONFIG_BAC_PWR_ALERT */

#endif /* BAC_SERVICES_PWR_ALERT_H */
