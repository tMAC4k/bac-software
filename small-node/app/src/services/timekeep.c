/* SPDX-License-Identifier: Apache-2.0 */

#include "timekeep.h"

#include <errno.h>
#include <time.h>

#include <zephyr/device.h>
#include <zephyr/drivers/rtc.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/timeutil.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>

LOG_MODULE_REGISTER(timekeep, CONFIG_LOG_DEFAULT_LEVEL);

static const struct device *const rtc_dev = DEVICE_DT_GET(DT_NODELABEL(rtc));

#define TIME_STACK_SIZE 1024
#define TIME_PRIORITY   9

static K_THREAD_STACK_DEFINE(time_stack, TIME_STACK_SIZE);
static struct k_thread time_thread;

uint32_t bac_time_get_epoch(void)
{
	struct rtc_time rt;

	if (!device_is_ready(rtc_dev)) {
		return 0U;
	}
	/* -ENODATA when the RTC has never been set since cold start. */
	if (rtc_get_time(rtc_dev, &rt) != 0) {
		return 0U;
	}

	const time_t epoch = timeutil_timegm(rtc_time_to_tm(&rt));
	if (epoch < 0) {
		return 0U;
	}
	return (uint32_t)epoch;
}

/* Reject an obviously-bogus epoch (a corrupt or zeroed time packet) so it cannot
 * set the RTC to a nonsense past date. Floor only, no upper bound: the SBC's
 * GNSS/NTP time is always after this, and not capping the future avoids
 * artificially limiting a long mission clock. */
#define BAC_TIME_EPOCH_MIN 1704067200U /* 2024-01-01T00:00:00Z */

int bac_time_set_epoch(uint32_t epoch)
{
	struct tm tmv;
	struct rtc_time rt = {0};
	const time_t t = (time_t)epoch;

	if (epoch < BAC_TIME_EPOCH_MIN) {
		LOG_WRN("time set rejected: epoch %u below floor %u", epoch,
			(uint32_t)BAC_TIME_EPOCH_MIN);
		return -EINVAL;
	}

	if (!device_is_ready(rtc_dev)) {
		return -ENODEV;
	}

	(void)gmtime_r(&t, &tmv);
	rt.tm_sec = tmv.tm_sec;
	rt.tm_min = tmv.tm_min;
	rt.tm_hour = tmv.tm_hour;
	rt.tm_mday = tmv.tm_mday;
	rt.tm_mon = tmv.tm_mon;
	rt.tm_year = tmv.tm_year;
	rt.tm_wday = tmv.tm_wday;
	rt.tm_yday = tmv.tm_yday;
	rt.tm_isdst = -1;

	return rtc_set_time(rtc_dev, &rt);
}

static void time_server_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *pkt;

	if (csp_bind(&sock, BAC_PORT_TIME) != CSP_ERR_NONE) {
		LOG_ERR("time server: bind failed on port %d", BAC_PORT_TIME);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("time server: listen failed");
		return;
	}

	LOG_INF("time server started on port %d", BAC_PORT_TIME);

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		pkt = csp_read(conn, 1000);
		if (pkt != NULL) {
			if (pkt->length >= sizeof(struct bac_time_msg)) {
				const struct bac_time_msg *m =
					(const struct bac_time_msg *)pkt->data;
				const int ret = bac_time_set_epoch(m->epoch);

				LOG_INF("RTC set to epoch %u (src=%u) -> %d", m->epoch, m->source,
					ret);
			} else {
				LOG_WRN("time server: short packet (%u bytes)", pkt->length);
			}
			csp_buffer_free(pkt);
		}
		csp_close(conn);
	}
}

void bac_time_server_start(void)
{
	k_thread_create(&time_thread, time_stack, K_THREAD_STACK_SIZEOF(time_stack),
			time_server_task, NULL, NULL, NULL, TIME_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&time_thread, "eps_time");
}
