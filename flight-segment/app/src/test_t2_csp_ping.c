/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t2_csp_ping.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

LOG_MODULE_REGISTER(test_t2, CONFIG_LOG_DEFAULT_LEVEL);

#define T2_PING_COUNT    10
#define T2_PING_TIMEOUT  1000 /* ms */
#define T2_PING_SIZE     10   /* bytes */
#define T2_PING_INTERVAL K_SECONDS(2)

#define T2_SERVER_STACK_SIZE 1024
#define T2_SERVER_PRIORITY   7

static K_THREAD_STACK_DEFINE(server_stack, T2_SERVER_STACK_SIZE);
static struct k_thread server_thread;

static void t2_server_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;

	if (csp_bind(&sock, CSP_ANY) != CSP_ERR_NONE) {
		LOG_ERR("T2 Server: bind failed");
		return;
	}
	if (csp_listen(&sock, 10) != CSP_ERR_NONE) {
		LOG_ERR("T2 Server: listen failed");
		return;
	}

	LOG_INF("T2 Server: listening on all ports");

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		csp_packet_t *pkt = csp_read(conn, 0);

		if (pkt != NULL) {
			csp_service_handler(pkt);
		}
		csp_close(conn);
	}
}

static void t2_server(void)
{
	LOG_INF("T2 Server: starting CSP service handler");

	k_thread_create(&server_thread, server_stack, K_THREAD_STACK_SIZEOF(server_stack),
			t2_server_task, NULL, NULL, NULL, T2_SERVER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&server_thread, "t2_server");

	/* Server runs indefinitely */
	k_sleep(K_FOREVER);
}

static void t2_client(void)
{
	int rtt;
	uint32_t success = 0;

	LOG_INF("T2 Client: pinging node %d, %d attempts", CONFIG_BAC_PEER_ADDRESS, T2_PING_COUNT);

	/* Brief delay to let server initialize */
	k_sleep(K_SECONDS(2));

	for (int i = 0; i < T2_PING_COUNT; i++) {
		rtt = csp_ping(CONFIG_BAC_PEER_ADDRESS, T2_PING_TIMEOUT, T2_PING_SIZE, CSP_O_NONE);
		if (rtt >= 0) {
			success++;
			LOG_INF("Ping %d/%d: RTT = %u ms", i + 1, T2_PING_COUNT, rtt);
		} else {
			LOG_WRN("Ping %d/%d: timeout", i + 1, T2_PING_COUNT);
		}

		k_sleep(T2_PING_INTERVAL);
	}

	LOG_INF("=== T2 Results ===");
	LOG_INF("Success: %u/%d", success, T2_PING_COUNT);

	if (success == T2_PING_COUNT) {
		LOG_INF("T2 PASS");
	} else {
		LOG_ERR("T2 FAIL: %u/%d pings succeeded", success, T2_PING_COUNT);
	}
}

void test_t2_run(void)
{
	LOG_INF("=== T2: CSP Ping Test ===");

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		t2_server();
	} else {
		t2_client();
	}
}
