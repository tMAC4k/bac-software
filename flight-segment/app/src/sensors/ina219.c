/* SPDX-License-Identifier: Apache-2.0 */

#include "ina219.h"

#include <errno.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(ina219, CONFIG_LOG_DEFAULT_LEVEL);

/* cppcheck-suppress syntaxError ; DT_NODELABEL is a Zephyr build-time macro
 * (resolved by the devicetree generator), opaque to cppcheck. The Zephyr
 * compile path validates these references during build. */
#if !DT_NODE_EXISTS(DT_NODELABEL(ina219_3v3)) || !DT_NODE_EXISTS(DT_NODELABEL(ina219_bat)) ||      \
	!DT_NODE_EXISTS(DT_NODELABEL(ina219_5v))
#error "CONFIG_BAC_SENSOR_INA219 requires ina219_3v3, ina219_bat and ina219_5v node labels in the board devicetree"
#endif

static const struct device *const rail_dev[BAC_INA219_RAIL_COUNT] = {
	[BAC_INA219_RAIL_3V3] = DEVICE_DT_GET(DT_NODELABEL(ina219_3v3)),
	[BAC_INA219_RAIL_BAT] = DEVICE_DT_GET(DT_NODELABEL(ina219_bat)),
	[BAC_INA219_RAIL_5V] = DEVICE_DT_GET(DT_NODELABEL(ina219_5v)),
};

int bac_ina219_read(enum bac_ina219_rail rail, struct bac_ina219_reading *out)
{
	struct sensor_value v_bus, v_cur, v_pwr;
	int64_t mv, ma, mw;
	const struct device *dev;
	int ret;

	if (out == NULL) {
		return -EINVAL;
	}
	if (rail >= BAC_INA219_RAIL_COUNT) {
		return -EINVAL;
	}

	dev = rail_dev[rail];
	if (!device_is_ready(dev)) {
		return -ENODEV;
	}

	ret = sensor_sample_fetch(dev);
	if (ret != 0) {
		LOG_WRN("rail %d: sensor_sample_fetch failed: %d", rail, ret);
		return ret;
	}

	ret = sensor_channel_get(dev, SENSOR_CHAN_VOLTAGE, &v_bus);
	if (ret != 0) {
		LOG_WRN("rail %d: voltage channel_get failed: %d", rail, ret);
		return ret;
	}
	ret = sensor_channel_get(dev, SENSOR_CHAN_CURRENT, &v_cur);
	if (ret != 0) {
		LOG_WRN("rail %d: current channel_get failed: %d", rail, ret);
		return ret;
	}
	ret = sensor_channel_get(dev, SENSOR_CHAN_POWER, &v_pwr);
	if (ret != 0) {
		LOG_WRN("rail %d: power channel_get failed: %d", rail, ret);
		return ret;
	}

	mv = sensor_value_to_milli(&v_bus);
	ma = sensor_value_to_milli(&v_cur);
	mw = sensor_value_to_milli(&v_pwr);

	out->status_bits = 0;
	if (mv > UINT16_MAX) {
		out->status_bits |= BAC_INA219_OOR_VBUS_HI;
	}
	if (ma > INT16_MAX) {
		out->status_bits |= BAC_INA219_OOR_IBUS_HI;
	} else if (ma < INT16_MIN) {
		out->status_bits |= BAC_INA219_OOR_IBUS_LO;
	}
	if (mw > UINT16_MAX) {
		out->status_bits |= BAC_INA219_OOR_PWR_HI;
	}
	if (out->status_bits != 0) {
		LOG_WRN("rail %d: out-of-range mv=%lld ma=%lld mw=%lld flags=0x%02x", rail,
			(long long)mv, (long long)ma, (long long)mw, out->status_bits);
	}

	out->bus_mV = (uint16_t)(mv < 0 ? 0 : (mv > UINT16_MAX ? UINT16_MAX : mv));
	out->current_mA = (int16_t)(ma < INT16_MIN ? INT16_MIN : (ma > INT16_MAX ? INT16_MAX : ma));
	out->power_mW = (uint16_t)(mw < 0 ? 0 : (mw > UINT16_MAX ? UINT16_MAX : mw));

	return 0;
}
