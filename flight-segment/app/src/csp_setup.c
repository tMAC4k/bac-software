/* SPDX-License-Identifier: Apache-2.0 */

#include "csp_setup.h"

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>
#include <csp/drivers/can_zephyr.h>

LOG_MODULE_REGISTER(csp_setup, CONFIG_LOG_DEFAULT_LEVEL);

#define CSP_ROUTER_STACK_SIZE 1024
#define CSP_ROUTER_PRIORITY   2

static K_THREAD_STACK_DEFINE(router_stack, CSP_ROUTER_STACK_SIZE);
static struct k_thread router_thread;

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

	LOG_INF("Initializing CSP — node address %d",
		CONFIG_BAC_NODE_ADDRESS);

	csp_init();

	/* Open CAN interface via Zephyr CAN driver.
	 * Filter: accept packets addressed to this node only.
	 */
	ret = csp_can_open_and_add_interface(can_dev,
					     CSP_IF_CAN_DEFAULT_NAME,
					     CONFIG_BAC_NODE_ADDRESS,
					     500000,
					     CONFIG_BAC_NODE_ADDRESS,
					     0x3FFF,
					     &can_iface);
	if (ret != CSP_ERR_NONE) {
		LOG_ERR("Failed to open CAN interface: %d", ret);
		return -EIO;
	}

	/* Set as default interface */
	can_iface->is_default = 1;

	LOG_INF("CSP CAN interface opened, starting router task");

	k_thread_create(&router_thread, router_stack,
			K_THREAD_STACK_SIZEOF(router_stack),
			csp_router_task, NULL, NULL, NULL,
			CSP_ROUTER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&router_thread, "csp_router");

	return 0;
}
