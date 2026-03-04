# SPDX-License-Identifier: Apache-2.0
#
# bac_hk — BAC Housekeeping collection application
#
# Collects housekeeping telemetry from MCU nodes (via csp_bridge)
# and local OBC sensors (INA260, BNO086), stores it, and publishes
# to the cFS Software Bus for downlink via to_lab.

project(BAC_HK C)

set(APP_SRC_FILES
    fsw/src/bac_hk_app.c
)

set(APP_TABLE_FILES)

add_cfe_app(bac_hk ${APP_SRC_FILES})

target_include_directories(bac_hk PUBLIC
    fsw/src
)
