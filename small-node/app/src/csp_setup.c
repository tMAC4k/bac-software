/* SPDX-License-Identifier: Apache-2.0 */

#include "csp_setup.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#if defined(CONFIG_BAC_CSP_TRACE)
#include <stdarg.h>
#include <zephyr/sys/printk.h>
#endif

#include <csp/csp.h>
#include <csp/csp_debug.h>
#include <csp/drivers/can_zephyr.h>
#if defined(CONFIG_BAC_CSP_UART)
#include <csp/drivers/usart.h>
#endif

LOG_MODULE_REGISTER(csp_setup, CONFIG_LOG_DEFAULT_LEVEL);

#define CSP_ROUTER_STACK_SIZE 1024
#define CSP_ROUTER_PRIORITY   2

static K_THREAD_STACK_DEFINE(router_stack, CSP_ROUTER_STACK_SIZE);
static struct k_thread router_thread;

/* Primary CAN interface (the chosen zephyr,canbus); kept for runtime stats
 * and, on boards with a redundant bus, for failover. */
static csp_iface_t *g_can_iface;

#if defined(CONFIG_BAC_CSP_TRACE)
/* libcsp enables its packet trace code for Zephyr, but deliberately supplies
 * an empty weak print backend. Override it in trace builds so the INP/OUT
 * lines reach the board console (UART4 in the Renode EPS overlay). */
void csp_print_func(const char *fmt, ...)
{
	va_list args;

	va_start(args, fmt);
	vprintk(fmt, args);
	va_end(args);
}
#endif

/*
 * Redundant CAN failover. The EPS node app (the only build with a second
 * TCAN334 and a `can-redundant` alias) opens a second CSP interface in standby
 * and switches the default route to it on a primary-bus failure. Other builds
 * compile this out and bac_csp_failover() becomes a no-op. Gated on the EPS
 * config rather than DT_NODE_EXISTS() so the static analyzer can evaluate it.
 */
#if defined(CONFIG_BAC_NODE_EPS)
#define BAC_HAVE_REDUNDANT_CAN 1
static const struct device *const can2_dev = DEVICE_DT_GET(DT_ALIAS(can_redundant));
static csp_iface_t *g_can2_iface;
static atomic_t can_failed_over;
#endif

static void csp_router_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (1) {
		csp_route_work();
	}
}

int bac_csp_init(void)
{
	int ret;
	csp_iface_t *can_iface = NULL;
	const struct device *can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

	if (!device_is_ready(can_dev)) {
		LOG_ERR("CAN device not ready");
		return -ENODEV;
	}

	LOG_INF("Initializing CSP — node address %d", CONFIG_BAC_NODE_ADDRESS);

	csp_init();
#if defined(CONFIG_BAC_CSP_TRACE)
	csp_dbg_packet_print = 1U;
	LOG_INF("CSP packet trace enabled (INP/OUT on console)");
#endif

	/* Open CAN interface via Zephyr CAN driver.
	 * Filter: accept packets addressed to this node only.
	 */
	ret = csp_can_open_and_add_interface(can_dev, CSP_IF_CAN_DEFAULT_NAME,
					     CONFIG_BAC_NODE_ADDRESS, 500000,
					     CONFIG_BAC_NODE_ADDRESS, 0x3FFF, &can_iface);
	if (ret != CSP_ERR_NONE) {
		LOG_ERR("Failed to open CAN interface: %d", ret);
		return -EIO;
	}

	/* Set as default interface */
	can_iface->is_default = 1;
	g_can_iface = can_iface;

#if defined(BAC_HAVE_REDUNDANT_CAN)
	/* Open the redundant bus in standby (not default). It only carries
	 * traffic after bac_csp_failover() flips the default route. */
	if (device_is_ready(can2_dev)) {
		csp_iface_t *iface2 = NULL;

		ret = csp_can_open_and_add_interface(can2_dev, "CAN2", CONFIG_BAC_NODE_ADDRESS,
						     500000, CONFIG_BAC_NODE_ADDRESS, 0x3FFF,
						     &iface2);
		if (ret == CSP_ERR_NONE) {
			g_can2_iface = iface2;
			LOG_INF("Redundant CAN interface ready (standby)");
		} else {
			LOG_WRN("Redundant CAN open failed: %d (failover disabled)", ret);
		}
	} else {
		LOG_WRN("Redundant CAN device not ready (failover disabled)");
	}
#endif

#if defined(CONFIG_BAC_CSP_UART)
	/* Bench: add a CSP KISS interface on the chosen UART and make it the
	 * default route, so a host with a serial adapter can exercise commands
	 * (port 12), HK (11), SYNC (9) and receive FDIR alerts (17) without a
	 * CAN bus. Flight builds leave CONFIG_BAC_CSP_UART off and stay on CAN. */
	{
		static const csp_usart_conf_t kiss_conf = {
			.device = DEVICE_DT_NAME(DT_CHOSEN(bac_csp_uart)),
			.baudrate = 115200,
			.databits = 8,
			.stopbits = 1,
			.paritysetting = 0,
		};
		csp_iface_t *kiss_iface = NULL;

		ret = csp_usart_open_and_add_kiss_interface(&kiss_conf, "KISS",
							    CONFIG_BAC_NODE_ADDRESS, &kiss_iface);
		if (ret == CSP_ERR_NONE && kiss_iface != NULL) {
			can_iface->is_default = 0;
			kiss_iface->is_default = 1;
			LOG_INF("CSP KISS bench interface on %s is the default route",
				kiss_conf.device);
		} else {
			LOG_WRN("CSP KISS open failed: %d (routing stays on CAN)", ret);
		}
	}
#endif

	LOG_INF("CSP CAN interface opened, starting router task");

	k_thread_create(&router_thread, router_stack, K_THREAD_STACK_SIZEOF(router_stack),
			csp_router_task, NULL, NULL, NULL, CSP_ROUTER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&router_thread, "csp_router");

	return 0;
}

void bac_csp_failover(void)
{
#if defined(BAC_HAVE_REDUNDANT_CAN)
	/* Test-and-set so the route flip happens exactly once even if called
	 * concurrently. Failover is one-way: after this the health monitor still
	 * watches the primary controller only (no fail-back, no CAN2 monitoring),
	 * which is a known limitation pending T6 on-bus validation. */
	if (g_can2_iface == NULL || !atomic_cas(&can_failed_over, 0, 1)) {
		return;
	}
	LOG_ERR("CAN failover: switching the default route to the redundant bus");
	if (g_can_iface != NULL) {
		g_can_iface->is_default = 0;
	}
	g_can2_iface->is_default = 1;
#endif
}

void bac_csp_get_stats(uint32_t *tx, uint32_t *rx, uint32_t *err)
{
	const csp_iface_t *iface = g_can_iface;

	if (tx == NULL || rx == NULL || err == NULL) {
		return;
	}
#if defined(BAC_HAVE_REDUNDANT_CAN)
	if (atomic_get(&can_failed_over) != 0 && g_can2_iface != NULL) {
		iface = g_can2_iface;
	}
#endif
	if (iface == NULL) {
		*tx = 0U;
		*rx = 0U;
		*err = 0U;
		return;
	}
	*tx = iface->tx;
	*rx = iface->rx;
	*err = iface->tx_error + iface->rx_error;
}
