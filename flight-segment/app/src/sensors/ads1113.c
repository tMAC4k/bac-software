/* SPDX-License-Identifier: Apache-2.0 */

#include "ads1113.h"

#include <errno.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(ads1113, CONFIG_LOG_DEFAULT_LEVEL);

/* cppcheck-suppress syntaxError ; DT_NODELABEL is a Zephyr build-time macro
 * (resolved by the devicetree generator), opaque to cppcheck. The Zephyr
 * compile path validates this reference during build. */
#if !DT_NODE_EXISTS(DT_NODELABEL(ads1113))
#error "CONFIG_BAC_SENSOR_ADS1113 requires an `ads1113` node label in the board devicetree"
#endif

static const struct device *const ads1113_dev = DEVICE_DT_GET(DT_NODELABEL(ads1113));

/* The ADS1113 internal MUX register is hardwired to AIN0–AIN1 differential;
 * the values below mirror what the Zephyr ads1x1x driver writes to MUX. */
#define ADS1113_INPUT_POSITIVE 0
#define ADS1113_INPUT_NEGATIVE 1

static const struct adc_channel_cfg ads1113_ch_cfg = {
	.gain = ADC_GAIN_1, /* ±2.048 V FSR (default) */
	.reference = ADC_REF_INTERNAL,
	.acquisition_time = ADC_ACQ_TIME_DEFAULT,
	.channel_id = 0,
	.differential = 1,
	.input_positive = ADS1113_INPUT_POSITIVE,
	.input_negative = ADS1113_INPUT_NEGATIVE,
};

int bac_ads1113_init(void)
{
	int ret;

	if (!device_is_ready(ads1113_dev)) {
		LOG_ERR("ADS1113 device not ready");
		return -ENODEV;
	}

	ret = adc_channel_setup(ads1113_dev, &ads1113_ch_cfg);
	if (ret != 0) {
		LOG_ERR("adc_channel_setup failed: %d", ret);
		return ret;
	}

	LOG_INF("ADS1113 ready: AIN0-AIN1 differential, ±2.048 V FSR, LSB=62.5 µV");
	return 0;
}

int bac_ads1113_read_raw(int16_t *out_raw)
{
	int16_t sample;
	struct adc_sequence seq = {
		.channels = BIT(0),
		.buffer = &sample,
		.buffer_size = sizeof(sample),
		.resolution = 16,
	};
	int ret;

	if (out_raw == NULL) {
		return -EINVAL;
	}
	if (!device_is_ready(ads1113_dev)) {
		return -ENODEV;
	}

	ret = adc_read(ads1113_dev, &seq);
	if (ret != 0) {
		LOG_WRN("adc_read failed: %d", ret);
		return ret;
	}

	*out_raw = sample;
	return 0;
}

int32_t bac_ads1113_raw_to_uV(int16_t raw)
{
	/* LSB = 62.5 µV. Keep integer math: 62.5 = 125/2. */
	return ((int32_t)raw * 125) / 2;
}

int32_t bac_ads1113_raw_to_battery_mV(int16_t raw)
{
	/* V_BAT_mV = raw * LSB_uV  * (R_TOP + R_BOT) / (R_BOT * 1000)
	 *          = raw * 62.5    * (90k  + 16k)    / (16k   * 1000)
	 *          = raw * (125/2) * 106k            / 16000k
	 *          = raw * 6625    / 16000
	 *
	 * The numerator constant 6625 collapses 62.5 * 106 to one multiply,
	 * preserving sub-mV resolution with a single integer division. Max
	 * product |raw| * 6625 = 32767 * 6625 = 2.17e8, well inside int32.
	 */
	return ((int32_t)raw * 6625) / 16000;
}

int bac_ads1113_read_battery_mV(int32_t *out_mV)
{
	int16_t raw;
	int ret;

	if (out_mV == NULL) {
		return -EINVAL;
	}

	ret = bac_ads1113_read_raw(&raw);
	if (ret != 0) {
		return ret;
	}

	*out_mV = bac_ads1113_raw_to_battery_mV(raw);
	return 0;
}
