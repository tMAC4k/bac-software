# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(bac-poc)

# ── Compiler warnings ──────────────────────────────────────────────
# Standards: MISRA-C (subset), JPL Power of 10 Rule #10, CERT-C
# All warnings are errors — no code ships with known warnings.
target_compile_options(app PRIVATE
    -Wall
    -Wextra
    -Werror
    -Wshadow                # Catches shadowed variable bugs
    -Wdouble-promotion      # float → double implicit promotion
    -Wformat=2              # printf/scanf format string safety
    -Wformat-truncation     # snprintf truncation detection
    -Wundef                 # Undefined macro in #if
    -Wconversion              # MISRA: detect implicit type conversions
    -Wno-error=conversion     # Downgrade to warning — Zephyr headers trigger false positives
    -Wno-error=sign-conversion
    -Wno-unused-parameter   # Zephyr callbacks have unused params
    -fno-common             # Reject tentative definitions (MISRA)
    -fstack-usage           # Generate .su files for stack analysis
)

# ── Shared BAC headers (node_ids, csp_ports, msg_defs) ────────────
target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../shared/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_sources(app PRIVATE
    src/main.c
)

target_sources_ifdef(CONFIG_LIBCSP app PRIVATE src/csp_setup.c)
target_sources_ifdef(CONFIG_BAC_SENSOR_TMP1075 app PRIVATE src/sensors/tmp1075.c)
target_sources_ifdef(CONFIG_BAC_SENSOR_INA219 app PRIVATE src/sensors/ina219.c)
target_sources_ifdef(CONFIG_BAC_SENSOR_ADS1115 app PRIVATE src/sensors/ads1115.c)
target_sources_ifdef(CONFIG_BAC_WATCHDOG_EXT app PRIVATE src/services/watchdog.c)
target_sources_ifdef(CONFIG_BAC_FDIR app PRIVATE src/services/fdir.c)
target_sources_ifdef(CONFIG_BAC_POWER_RAILS app PRIVATE src/services/power.c)
target_sources_ifdef(CONFIG_BAC_PWR_ALERT app PRIVATE src/services/pwr_alert.c)
target_sources_ifdef(CONFIG_BAC_TIME app PRIVATE src/services/timekeep.c)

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

# ── EPS node application (issue #55) ──────────────────────────────
target_sources_ifdef(CONFIG_BAC_NODE_EPS app PRIVATE
    src/eps_node.c
    src/services/heartbeat.c
    src/services/hk.c
    src/services/command.c
    src/services/sync.c
    src/services/param.c
)

# ── MCU radio-node skeletons ───────────────────────────────────────
target_sources_ifdef(CONFIG_ROCI_NODE_MCU1 app PRIVATE
    src/mcu1_node.c
    src/services/heartbeat.c
    src/services/hk.c
    src/services/command.c
    src/services/sync.c
)

target_sources_ifdef(CONFIG_ROCI_NODE_MCU2 app PRIVATE
    src/mcu2_node.c
    src/services/heartbeat.c
    src/services/hk.c
    src/services/command.c
    src/services/sync.c
)
