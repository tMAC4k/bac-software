/* SPDX-License-Identifier: Apache-2.0 */

#include "test_t2_csp_ping.h"

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include <csp/csp.h>

LOG_MODULE_REGISTER(test_t2, CONFIG_LOG_DEFAULT_LEVEL);

#define T2_PING_TIMEOUT 1000 /* ms */
#define T2_PING_SIZE    10   /* bytes */
#define T2_LED_ON_MS    500

#define T2_SERVER_STACK_SIZE 1024
#define T2_SERVER_PRIORITY   7

/* LED for ping-pong visual */
static const struct gpio_dt_spec ping_led = GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

/* Result struct readable via debugger */
volatile struct {
	uint32_t magic; /* 0xBAC0CAFE updated each ping */
	uint32_t pings_ok;
	uint32_t pings_fail;
	uint32_t passed;
} t2_result;

static K_THREAD_STACK_DEFINE(server_stack, T2_SERVER_STACK_SIZE);
static struct k_thread server_thread;

static void t2_server_task(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	csp_socket_t sock = {0};
	csp_conn_t *conn;
	uint32_t rx_count = 0;

	if (csp_bind(&sock, CSP_ANY) != CSP_ERR_NONE) {
		LOG_ERR("T2 Server: bind failed");
		return;
	}
	if (csp_listen(&sock, 10) != CSP_ERR_NONE) {
		LOG_ERR("T2 Server: listen failed");
		return;
	}

	LOG_INF("T2 Server: listening — LED lights up on each ping received");

	while (1) {
		conn = csp_accept(&sock, CSP_MAX_TIMEOUT);
		if (conn == NULL) {
			continue;
		}

		csp_packet_t *pkt = csp_read(conn, 0);

		if (pkt != NULL) {
			rx_count++;

			/* Reply first (so client gets pong quickly) */
			csp_service_handler(pkt);
			csp_close(conn);

			/* Then flash LED — this is our visual "I got a ping" */
			gpio_pin_set_dt(&ping_led, 1);
			k_sleep(K_MSEC(T2_LED_ON_MS));
			gpio_pin_set_dt(&ping_led, 0);

			LOG_INF("T2 Server: ping #%u handled", rx_count);
			t2_result.pings_ok = rx_count;
			t2_result.magic = 0xBAC0CAFE;
			t2_result.passed = 1;
		} else {
			csp_close(conn);
		}
	}
}

static void t2_server(void)
{
	LOG_INF("T2 Server: starting CSP ping-pong");

	k_thread_create(&server_thread, server_stack, K_THREAD_STACK_SIZEOF(server_stack),
			t2_server_task, NULL, NULL, NULL, T2_SERVER_PRIORITY, 0, K_NO_WAIT);
	k_thread_name_set(&server_thread, "t2_server");

	k_sleep(K_FOREVER);
}

static void t2_client(void)
{
	int rtt;
	uint32_t success = 0;
	uint32_t fail = 0;
	uint32_t round = 0;

	LOG_INF("T2 Client: CSP ping-pong with node %d (infinite)", CONFIG_BAC_PEER_ADDRESS);

	/* Let server initialize */
	k_sleep(K_SECONDS(2));

	while (1) {
		round++;

		/* Send ping and wait for pong */
		rtt = csp_ping(CONFIG_BAC_PEER_ADDRESS, T2_PING_TIMEOUT, T2_PING_SIZE, CSP_O_NONE);

		if (rtt >= 0) {
			success++;

			/*
			 * Wait for server LED to finish (500ms) then light ours.
			 * This creates the alternating effect:
			 *   Server LED ON 500ms → OFF → Client LED ON 500ms → OFF
			 */
			k_sleep(K_MSEC(T2_LED_ON_MS + 50));
			gpio_pin_set_dt(&ping_led, 1);
			k_sleep(K_MSEC(T2_LED_ON_MS));
			gpio_pin_set_dt(&ping_led, 0);

			if ((round % 10) == 0) {
				LOG_INF("Ping %u: RTT=%u ms (ok=%u fail=%u)", round, rtt, success,
					fail);
			}
		} else {
			fail++;
			LOG_WRN("Ping %u: timeout (ok=%u fail=%u)", round, success, fail);
		}

		t2_result.pings_ok = success;
		t2_result.pings_fail = fail;
		t2_result.passed = (fail == 0) ? 1 : 0;
		t2_result.magic = 0xBAC0CAFE;

		/* Brief pause before next ping */
		k_sleep(K_MSEC(100));
	}
}

void test_t2_run(void)
{
	LOG_INF("=== T2: CSP Ping-Pong (LED visual) ===");

	/* Configure LED — disable blink thread, we control it manually */
	if (gpio_is_ready_dt(&ping_led)) {
		gpio_pin_configure_dt(&ping_led, GPIO_OUTPUT_INACTIVE);
	}

	if (IS_ENABLED(CONFIG_BAC_NODE_ROLE_SERVER)) {
		t2_server();
	} else {
		t2_client();
	}
}
