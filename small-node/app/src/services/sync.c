/* SPDX-License-Identifier: Apache-2.0 */

#include "sync.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

#include <bac/csp_ports.h>

#include "hk.h"

LOG_MODULE_REGISTER(sync, CONFIG_LOG_DEFAULT_LEVEL);

#define SYNC_STACK_SIZE 1024
#define SYNC_PRIORITY   9

static K_THREAD_STACK_DEFINE(sync_stack, SYNC_STACK_SIZE);
static struct k_thread sync_thread;

static void sync_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	csp_packet_t *pkt;

	if (csp_bind(&sock, BAC_PORT_SYNC) != CSP_ERR_NONE) {
		LOG_ERR("sync server: bind failed on port %d", BAC_PORT_SYNC);
		return;
	}
	if (csp_listen(&sock, 5) != CSP_ERR_NONE) {
		LOG_ERR("sync server: listen failed");
		return;
	}

	LOG_INF("sync server started on port %d", BAC_PORT_SYNC);

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		/* The trigger payload (if any) is not used; the sync is the event. */
		pkt = csp_read(conn, 500);
		if (pkt != NULL) {
			csp_buffer_free(pkt);
		}
		csp_close(conn);

		/* Emit a fresh, time-aligned HK snapshot in response to the sync. */
		bac_hk_publish_now();
#if defined(CONFIG_BAC_CSP_TRACE)
		LOG_INF("sync received -> HK snapshot published");
#else
		LOG_DBG("sync received -> HK snapshot published");
#endif
	}
}

void bac_sync_server_start(void)
{
	k_thread_create(&sync_thread, sync_stack, K_THREAD_STACK_SIZEOF(sync_stack), sync_task,
			NULL, NULL, NULL, SYNC_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&sync_thread, "sync_server");
}
