/* SPDX-License-Identifier: Apache-2.0 */

#include "tmp1075.h"

#include <errno.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(tmp1075, CONFIG_LOG_DEFAULT_LEVEL);

/* cppcheck-suppress syntaxError ; DT_NODELABEL is a Zephyr build-time macro
 * (resolved by the devicetree generator), opaque to cppcheck. The Zephyr
 * compile path validates this reference during build. */
#if !DT_NODE_EXISTS(DT_NODELABEL(tmp1075))
#error "CONFIG_BAC_SENSOR_TMP1075 requires a `tmp1075` node label in the board devicetree"
#endif

static const struct device *const tmp1075_dev = DEVICE_DT_GET(DT_NODELABEL(tmp1075));

int bac_tmp1075_read_mC(int32_t *out_mC)
{
	struct sensor_value val;
	int ret;

	if (out_mC == NULL) {
		return -EINVAL;
	}
	if (!device_is_ready(tmp1075_dev)) {
		return -ENODEV;
	}

	ret = sensor_sample_fetch_chan(tmp1075_dev, SENSOR_CHAN_AMBIENT_TEMP);
	if (ret != 0) {
		LOG_WRN("sensor_sample_fetch_chan failed: %d", ret);
		return ret;
	}

	ret = sensor_channel_get(tmp1075_dev, SENSOR_CHAN_AMBIENT_TEMP, &val);
	if (ret != 0) {
		LOG_WRN("sensor_channel_get failed: %d", ret);
		return ret;
	}

	/* sensor_value: val1 = integer C, val2 = fractional micro-C */
	*out_mC = val.val1 * 1000 + val.val2 / 1000;
	return 0;
}
