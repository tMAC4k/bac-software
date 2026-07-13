/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_POWER_H
#define BAC_SERVICES_POWER_H

/**
 * EPS power-rail control.
 *
 * Drives the regulator-module enable lines (vreg1_en = VREG_1/5V,
 * vreg2_en = VREG_2/3V3) and the 3V3_AUX enable on the EPS Main Board v2,
 * and reads the PGOOD inputs back. This is what turns the EPS from a
 * passive monitor into an actuator: without it the EN pins sit at the
 * board default and the rails are not under firmware control.
 *
 * Maps the bacBus rail ids (enum bac_pwr_rail, msg_defs.h) onto the board
 * GPIOs:
 *   BAC_RAIL_5V_MAIN  -> vreg1_en  (+ vreg1_pgood)
 *   BAC_RAIL_3V3_MAIN -> vreg2_en  (+ vreg2_pgood)
 *   BAC_RAIL_3V3_AUX  -> aux_3v3_en (no PGOOD line)
 * BAC_RAIL_VBAT is not a switchable regulator rail here (it is gated by the
 * load switch, handled separately) and returns -EINVAL.
 *
 * When CONFIG_BAC_POWER_RAILS is disabled the API degrades to no-op stubs
 * (same pattern as the sensor drivers), so callers such as the HK builder
 * need no #ifdef guards.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <bac/msg_defs.h> /* enum bac_pwr_rail, BAC_PWR_ST_* state bits */

#if defined(CONFIG_BAC_POWER_RAILS)

/**
 * Configure the rail GPIOs and run the power-up sequence: enable 3V3_AUX,
 * then the two regulator rails, waiting up to CONFIG_BAC_RAIL_PGOOD_TIMEOUT_MS
 * for each PGOOD to assert. Logs and raises an FDIR alert on a PGOOD timeout.
 *
 * @return 0 if all rails reached PGOOD, -ETIMEDOUT if a rail did not (rails
 *         are still left enabled), -ENODEV if the GPIOs are not ready.
 */
int bac_power_rails_up(void);

/**
 * Enable or disable a single rail.
 * @return 0 on success, -EINVAL for a non-switchable rail, -ENODEV if the
 *         GPIO is not ready, or a negative GPIO error.
 */
int bac_power_set_rail(enum bac_pwr_rail rail, bool on);

/** @return the current pwr_rail_state bitfield (BAC_PWR_ST_*). */
uint8_t bac_power_rail_state(void);

/**
 * Enable or disable the battery charger (BQ25306 STB line). The charger is
 * enabled by default on the module (STB pulled low); driving STB high asserts
 * standby and stops charging.
 * @return 0 on success, -ENODEV if the GPIO is not ready.
 */
int bac_power_set_charger(bool enable);

/** @return true if the charger STAT line reads "charging" (open-drain low). */
bool bac_power_charging(void);

/**
 * Enable the load-switch (TPS1HB08) current/temperature diagnostics output.
 * The battery load switch itself is gated by the deployment-switch inhibit
 * hardware, not by firmware; this only drives the SNS diagnostics path.
 * @return 0 on success, -ENODEV if the GPIO is not ready.
 */
int bac_power_set_lsw_diag(bool enable);

#else /* !CONFIG_BAC_POWER_RAILS — no-op stubs */

static inline int bac_power_rails_up(void)
{
	return -ENODEV;
}

static inline int bac_power_set_rail(enum bac_pwr_rail rail, bool on)
{
	(void)rail;
	(void)on;
	return -ENODEV;
}

static inline uint8_t bac_power_rail_state(void)
{
	return 0U;
}

static inline int bac_power_set_charger(bool enable)
{
	(void)enable;
	return -ENODEV;
}

static inline bool bac_power_charging(void)
{
	return false;
}

static inline int bac_power_set_lsw_diag(bool enable)
{
	(void)enable;
	return -ENODEV;
}

#endif /* CONFIG_BAC_POWER_RAILS */

#endif /* BAC_SERVICES_POWER_H */
