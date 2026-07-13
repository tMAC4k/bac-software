/* SPDX-License-Identifier: Apache-2.0 */

#include "ads1115.h"

#include <errno.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(ads1115, CONFIG_LOG_DEFAULT_LEVEL);

/* cppcheck-suppress syntaxError ; DT_NODELABEL is a Zephyr build-time macro
 * (resolved by the devicetree generator), opaque to cppcheck. The Zephyr
 * compile path validates this reference during build. */
#if !DT_NODE_EXISTS(DT_NODELABEL(ads1115))
#error "CONFIG_BAC_SENSOR_ADS1115 requires an `ads1115` node label in the board devicetree"
#endif

static const struct device *const ads1115_dev = DEVICE_DT_GET(DT_NODELABEL(ads1115));

/* The Zephyr ti,ads1x1x driver maps each ``channel_id`` to a MUX
 * configuration. For ADS1115 the four single-ended channels are
 * ``input_positive = 0..3`` with ``differential = 0`` and the negative
 * input implicitly tied to GND inside the chip. We pre-configure all
 * four channels at init so ``bac_ads1115_read_raw`` only needs to
 * pick the right bit in ``adc_sequence::channels`` at runtime.
 */
static const struct adc_channel_cfg ads1115_ch_cfg[BAC_ADS1115_AIN_COUNT] = {
	[BAC_ADS1115_AIN0] =
		{
			.gain = ADC_GAIN_1,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time = ADC_ACQ_TIME_DEFAULT,
			.channel_id = (uint8_t)BAC_ADS1115_AIN0,
			.differential = 0,
			.input_positive = 0,
		},
	[BAC_ADS1115_AIN1] =
		{
			.gain = ADC_GAIN_1,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time = ADC_ACQ_TIME_DEFAULT,
			.channel_id = (uint8_t)BAC_ADS1115_AIN1,
			.differential = 0,
			.input_positive = 1,
		},
	[BAC_ADS1115_AIN2] =
		{
			.gain = ADC_GAIN_1,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time = ADC_ACQ_TIME_DEFAULT,
			.channel_id = (uint8_t)BAC_ADS1115_AIN2,
			.differential = 0,
			.input_positive = 2,
		},
	[BAC_ADS1115_AIN3] =
		{
			.gain = ADC_GAIN_1,
			.reference = ADC_REF_INTERNAL,
			.acquisition_time = ADC_ACQ_TIME_DEFAULT,
			.channel_id = (uint8_t)BAC_ADS1115_AIN3,
			.differential = 0,
			.input_positive = 3,
		},
};

int bac_ads1115_init(void)
{
	int ret;

	if (!device_is_ready(ads1115_dev)) {
		LOG_ERR("ADS1115 device not ready");
		return -ENODEV;
	}

	for (size_t i = 0; i < BAC_ADS1115_AIN_COUNT; i++) {
		ret = adc_channel_setup(ads1115_dev, &ads1115_ch_cfg[i]);
		if (ret != 0) {
			LOG_ERR("adc_channel_setup AIN%u failed: %d", (unsigned)i, ret);
			return ret;
		}
	}

	LOG_INF("ADS1115 ready: AIN0-AIN3 single-ended, ±2.048 V FSR, LSB=62.5 µV");
	return 0;
}

int bac_ads1115_read_raw(enum bac_ads1115_channel ch, int16_t *out_raw)
{
	int16_t sample;
	int ret;

	if (out_raw == NULL) {
		return -EINVAL;
	}
	if (ch >= BAC_ADS1115_AIN_COUNT) {
		return -EINVAL;
	}
	if (!device_is_ready(ads1115_dev)) {
		return -ENODEV;
	}

	struct adc_sequence seq = {
		.channels = BIT((unsigned int)ch),
		.buffer = &sample,
		.buffer_size = sizeof(sample),
		.resolution = 16,
	};

	ret = adc_read(ads1115_dev, &seq);
	if (ret != 0) {
		LOG_WRN("adc_read AIN%u failed: %d", (unsigned)ch, ret);
		return ret;
	}

	*out_raw = sample;
	return 0;
}

int32_t bac_ads1115_raw_to_uV(int16_t raw)
{
	/* LSB = 62.5 µV. Keep integer math: 62.5 = 125/2. */
	return ((int32_t)raw * 125) / 2;
}

int32_t bac_ads1115_raw_to_battery_mV(int16_t raw)
{
	/* V_BAT_mV = raw * LSB_uV  * (R_TOP + R_BOT) / (R_BOT * 1000)
	 *          = raw * 62.5    * (90k  + 16k)    / (16k   * 1000)
	 *          = raw * (125/2) * 106k            / 16000k
	 *          = raw * 6625    / 16000
	 *
	 * The numerator constant 6625 collapses 62.5 * 106 to one multiply,
	 * preserving sub-mV resolution with a single integer division. Max
	 * product |raw| * 6625 = 32767 * 6625 = 2.17e8, well inside int32.
	 *
	 * TODO(#25 plan step 3): swap 6625/16000 for the v2r4 ratio
	 * (100k / 5k1 → 105.1k / 5.1k) once the new boards are in hand.
	 */
	return ((int32_t)raw * 6625) / 16000;
}

int bac_ads1115_read_battery_mV(int32_t *out_mV)
{
	int16_t raw;
	int ret;

	if (out_mV == NULL) {
		return -EINVAL;
	}

	ret = bac_ads1115_read_raw((enum bac_ads1115_channel)CONFIG_BAC_ADS1115_BAT_CHANNEL, &raw);
	if (ret != 0) {
		return ret;
	}

	*out_mV = bac_ads1115_raw_to_battery_mV(raw);
	return 0;
}
