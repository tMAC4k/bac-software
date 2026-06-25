/* SPDX-License-Identifier: Apache-2.0 */

#include "pwr_alert.h"

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>
#include <bac/node_ids.h>

#include "sensors/ads1115.h"
#include "sensors/ina219.h"
#include "sensors/tmp1075.h"

LOG_MODULE_REGISTER(pwr_alert, CONFIG_LOG_DEFAULT_LEVEL);

/*
 * One bit per (rail, condition) tracked so each crossing alerts once and
 * re-arms on clear. Single-threaded access (always called from the rail
 * monitor), so a plain static is sufficient.
 */
enum {
	ALERT_3V3_UV,
	ALERT_3V3_OV,
	ALERT_3V3_OC,
	ALERT_5V_UV,
	ALERT_5V_OV,
	ALERT_5V_OC,
	ALERT_BAT_UV,
	ALERT_BAT_OV,
	ALERT_TEMP_OT,
	ALERT_COUNT
};
static uint16_t active_mask;

static void send_alert(enum bac_pwr_alert_type type, enum bac_pwr_rail rail, uint16_t measured,
		       uint16_t threshold)
{
	csp_conn_t *conn =
		csp_connect(CSP_PRIO_HIGH, BAC_NODE_SBC, BAC_PORT_PWR_ALERT, 0, CSP_O_NONE);
	if (conn == NULL) {
		LOG_WRN("pwr alert: connect to SBC failed");
		return;
	}

	csp_packet_t *pkt = csp_buffer_get(sizeof(struct bac_pwr_alert));
	if (pkt == NULL) {
		csp_close(conn);
		LOG_WRN("pwr alert: buffer alloc failed");
		return;
	}

	struct bac_pwr_alert *a = (struct bac_pwr_alert *)pkt->data;
	a->alert_type = (uint8_t)type;
	a->rail_id = (uint8_t)rail;
	a->measured_mV = measured;
	a->threshold_mV = threshold;
	a->timestamp_s = k_uptime_get_32() / 1000U;
	pkt->length = sizeof(struct bac_pwr_alert);

	csp_send(conn, pkt);
	csp_close(conn);
	LOG_WRN("PWR alert type=%d rail=%d meas=%u thr=%u", (int)type, (int)rail, measured,
		threshold);
}

/* Edge-evaluate one condition: alert once on the OK->active transition, re-arm
 * when it clears. For OT the measured/threshold fields carry deci-Celsius. */
static void eval(bool active, int bit, enum bac_pwr_alert_type type, enum bac_pwr_rail rail,
		 uint16_t measured, uint16_t threshold)
{
	const uint16_t m = (uint16_t)(1U << bit);

	if (active) {
		if ((active_mask & m) == 0U) {
			active_mask |= m;
			send_alert(type, rail, measured, threshold);
		}
	} else {
		active_mask &= (uint16_t)~m;
	}
}

void bac_pwr_alert_check(void)
{
	struct bac_ina219_reading r;
	int32_t v;

	if (bac_ina219_read(BAC_INA219_RAIL_3V3, &r) == 0) {
		eval(r.bus_mV < CONFIG_BAC_PWR_3V3_UV_MV, ALERT_3V3_UV, BAC_PWR_UNDER_VOLTAGE,
		     BAC_RAIL_3V3_MAIN, r.bus_mV, CONFIG_BAC_PWR_3V3_UV_MV);
		eval(r.bus_mV > CONFIG_BAC_PWR_3V3_OV_MV, ALERT_3V3_OV, BAC_PWR_OVER_VOLTAGE,
		     BAC_RAIL_3V3_MAIN, r.bus_mV, CONFIG_BAC_PWR_3V3_OV_MV);
		eval(r.current_mA > CONFIG_BAC_PWR_3V3_OC_MA, ALERT_3V3_OC, BAC_PWR_OVER_CURRENT,
		     BAC_RAIL_3V3_MAIN, (uint16_t)r.current_mA, CONFIG_BAC_PWR_3V3_OC_MA);
	}

	if (bac_ina219_read(BAC_INA219_RAIL_5V, &r) == 0) {
		eval(r.bus_mV < CONFIG_BAC_PWR_5V_UV_MV, ALERT_5V_UV, BAC_PWR_UNDER_VOLTAGE,
		     BAC_RAIL_5V_MAIN, r.bus_mV, CONFIG_BAC_PWR_5V_UV_MV);
		eval(r.bus_mV > CONFIG_BAC_PWR_5V_OV_MV, ALERT_5V_OV, BAC_PWR_OVER_VOLTAGE,
		     BAC_RAIL_5V_MAIN, r.bus_mV, CONFIG_BAC_PWR_5V_OV_MV);
		eval(r.current_mA > CONFIG_BAC_PWR_5V_OC_MA, ALERT_5V_OC, BAC_PWR_OVER_CURRENT,
		     BAC_RAIL_5V_MAIN, (uint16_t)r.current_mA, CONFIG_BAC_PWR_5V_OC_MA);
	}

	if (bac_ads1115_read_battery_mV(&v) == 0) {
		eval(v < CONFIG_BAC_PWR_BAT_UV_MV, ALERT_BAT_UV, BAC_PWR_UNDER_VOLTAGE,
		     BAC_RAIL_VBAT, (uint16_t)v, CONFIG_BAC_PWR_BAT_UV_MV);
		eval(v > CONFIG_BAC_PWR_BAT_OV_MV, ALERT_BAT_OV, BAC_PWR_OVER_VOLTAGE,
		     BAC_RAIL_VBAT, (uint16_t)v, CONFIG_BAC_PWR_BAT_OV_MV);
	}

	if (bac_tmp1075_read_mC(&v) == 0) {
		/* deci-Celsius in the alert fields so the value fits uint16_t. */
		eval(v > CONFIG_BAC_PWR_OT_MC, ALERT_TEMP_OT, BAC_PWR_OVER_TEMP, BAC_RAIL_3V3_AUX,
		     (uint16_t)(v / 100), (uint16_t)(CONFIG_BAC_PWR_OT_MC / 100));
	}
}
