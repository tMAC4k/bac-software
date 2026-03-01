# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bac-poc)

target_sources(app PRIVATE
    src/main.c
)

target_sources_ifdef(CONFIG_LIBCSP app PRIVATE src/csp_setup.c)

target_sources_ifdef(CONFIG_BAC_TEST_T1 app PRIVATE src/test_t1_can_raw.c)
target_sources_ifdef(CONFIG_BAC_TEST_T2 app PRIVATE src/test_t2_csp_ping.c)
target_sources_ifdef(CONFIG_BAC_TEST_T3 app PRIVATE
    src/test_t3_heartbeat.c
    src/services/heartbeat.c
)
target_sources_ifdef(CONFIG_BAC_TEST_T4 app PRIVATE
    src/test_t4_fragmented.c
    src/services/hk.c
)
target_sources_ifdef(CONFIG_BAC_TEST_T5 app PRIVATE
    src/test_t5_bus_error.c
    src/services/heartbeat.c
    src/services/hk.c
)
target_sources_ifdef(CONFIG_BAC_TEST_T6 app PRIVATE src/test_t6_failover.c)
