# SPDX-License-Identifier: Apache-2.0
#
# csp_bridge — CSP ↔ cFS Software Bus bridge application
#
# Receives CSP packets from MCU nodes via libcsp/SocketCAN and
# publishes them onto the cFS Software Bus (and vice versa).

project(CSP_BRIDGE C)

set(APP_SRC_FILES
    fsw/src/csp_bridge_app.c
)

set(APP_TABLE_FILES)

# Create the app module — this is a dynamically loaded cFS application
add_cfe_app(csp_bridge ${APP_SRC_FILES})

target_include_directories(csp_bridge PUBLIC
    fsw/src
    fsw/platform_inc
    fsw/mission_inc
)

# Link libcsp — will be provided by the Yocto sysroot or local install
# For native development builds, libcsp must be installed on the host.
target_link_libraries(csp_bridge csp)
