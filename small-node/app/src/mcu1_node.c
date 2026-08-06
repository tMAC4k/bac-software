/* SPDX-License-Identifier: Apache-2.0 */

#include "mcu1_node.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <bac/node_ids.h>

#include "services/command.h"
#include "services/heartbeat.h"
#include "services/hk.h"
#include "services/sync.h"
#include "services/timekeep.h"

LOG_MODULE_REGISTER(mcu1_node, CONFIG_LOG_DEFAULT_LEVEL);

BUILD_ASSERT(CONFIG_BAC_NODE_ADDRESS == BAC_NODE_MCU1,
	     "MCU-1 firmware must use CSP address BAC_NODE_MCU1");

void roci_mcu1_node_run(void)
{
	LOG_INF("MCU-1 node starting, CSP address %d, peer %d", BAC_NODE_MCU1, BAC_NODE_SBC);

	bac_heartbeat_tx_start();
	bac_hk_server_start();
	bac_hk_publish_start();
	bac_cmd_server_start(BAC_NODE_MCU1, NULL);
	bac_time_server_start();
	bac_sync_server_start();

	LOG_INF("MCU-1 common services ready (radio and GNSS drivers pending)");

	while (1) {
		k_sleep(K_FOREVER);
	}
}
