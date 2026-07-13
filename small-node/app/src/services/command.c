/* SPDX-License-Identifier: Apache-2.0 */

#include "command.h"

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/reboot.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>
#include <bac/msg_defs.h>
#include <bac/node_ids.h>

#include "eps_node.h"
#include "power.h"

LOG_MODULE_REGISTER(command, CONFIG_LOG_DEFAULT_LEVEL);

#define CMD_STACK_SIZE 1024
#define CMD_PRIORITY   8

/* Grace period after handing the reboot ack to CSP before resetting, so the ack
 * frame has a chance to leave the controller. Best-effort: the SBC should treat
 * the heartbeat gap as the authoritative reboot signal. */
#define CMD_REBOOT_ACK_DELAY_MS 100

static K_THREAD_STACK_DEFINE(cmd_stack, CMD_STACK_SIZE);
static struct k_thread cmd_thread;

/* Clamp an int errno-style return into the int8_t bac_cmd_resp.status field so
 * a driver code outside [-128, 127] cannot alias to a wrong (even positive)
 * status on the wire. */
static int8_t clamp_status(int r)
{
	if (r < -128) {
		return -128;
	}
	if (r > 127) {
		return 127;
	}
	return (int8_t)r;
}

/*
 * Execute a telecommand and return a status (0 = OK, negative errno-style on
 * failure). BAC_CMD_REBOOT does not reset here: the caller sends the response
 * first and reboots afterwards, so the SBC sees the acknowledgement.
 * Rail-id range checking is delegated to bac_power_set_rail (its switch default
 * rejects out-of-range / non-switchable ids), so the raw payload byte can be
 * cast to the enum here.
 *
 * NOTE: command authentication is intentionally deferred for the Dev Kit; the
 * EPS executes any well-formed command addressed to it. Authenticated uplink is
 * on the roadmap (see issue #39).
 */
static int8_t exec_cmd(const struct bac_cmd_msg *cmd)
{
	/* Defense in depth: CSP already routes by node address, but reject any
	 * command not addressed to this node so a misrouted or mis-forwarded
	 * frame becomes a no-op rather than acting on another node's command. */
	if (cmd->target_node != BAC_NODE_EPS) {
		LOG_WRN("command for node %u ignored (this is node %u)", cmd->target_node,
			BAC_NODE_EPS);
		return -EINVAL;
	}

	switch (cmd->cmd_id) {
	case BAC_CMD_NOP:
		return 0;
	case BAC_CMD_SET_RAIL:
		return clamp_status(bac_power_set_rail((enum bac_pwr_rail)cmd->payload[0],
						       cmd->payload[1] != 0U));
	case BAC_CMD_SET_CHARGER:
		return clamp_status(bac_power_set_charger(cmd->payload[0] != 0U));
	case BAC_CMD_SET_LSW_DIAG:
		return clamp_status(bac_power_set_lsw_diag(cmd->payload[0] != 0U));
	case BAC_CMD_ENTER_SAFE:
		bac_eps_set_mode(BAC_STATE_SAFE);
		return 0;
	case BAC_CMD_EXIT_SAFE:
		bac_eps_set_mode(BAC_STATE_NOMINAL);
		return 0;
	case BAC_CMD_REBOOT:
		LOG_WRN("reboot commanded");
		return 0;
	default:
		LOG_WRN("unknown command id %u", cmd->cmd_id);
		return -EINVAL;
	}
}

static void cmd_server_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *pkt;

	if (csp_bind(&sock, BAC_PORT_CMD) != CSP_ERR_NONE) {
		LOG_ERR("cmd server: bind failed on port %d", BAC_PORT_CMD);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("cmd server: listen failed");
		return;
	}

	LOG_INF("command server started on port %d", BAC_PORT_CMD);

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		pkt = csp_read(conn, 1000);
		if (pkt == NULL) {
			csp_close(conn);
			continue;
		}

		struct bac_cmd_resp resp = {0};
		bool do_reboot = false;

		if (pkt->length >= sizeof(struct bac_cmd_msg)) {
			const struct bac_cmd_msg *cmd = (const struct bac_cmd_msg *)pkt->data;

			resp.cmd_id = cmd->cmd_id;
			resp.seq = cmd->seq;
			do_reboot = (cmd->cmd_id == BAC_CMD_REBOOT);
			resp.status = exec_cmd(cmd);
			LOG_INF("cmd %u seq %u -> status %d", cmd->cmd_id, cmd->seq, resp.status);
		} else {
			LOG_WRN("cmd server: short packet (%u bytes)", pkt->length);
			resp.status = -EINVAL;
		}
		csp_buffer_free(pkt);

		/* Acknowledge with the execution status on the same connection. */
		csp_packet_t *rp = csp_buffer_get(sizeof(resp));
		if (rp != NULL) {
			memcpy(rp->data, &resp, sizeof(resp));
			rp->length = sizeof(resp);
			csp_send(conn, rp);
		}
		csp_close(conn);

		/* Reboot only after the ack has been handed to CSP. */
		if (do_reboot && resp.status == 0) {
			k_sleep(K_MSEC(CMD_REBOOT_ACK_DELAY_MS));
			sys_reboot(SYS_REBOOT_COLD);
		}
	}
}

void bac_cmd_server_start(void)
{
	k_thread_create(&cmd_thread, cmd_stack, K_THREAD_STACK_SIZEOF(cmd_stack), cmd_server_task,
			NULL, NULL, NULL, CMD_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&cmd_thread, "eps_cmd");
}
