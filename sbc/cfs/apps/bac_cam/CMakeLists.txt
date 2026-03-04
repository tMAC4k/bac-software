# SPDX-License-Identifier: Apache-2.0
#
# bac_cam — BAC Camera capture application
#
# Captures images from the dual CSI cameras on the CM5 carrier board
# using libcamera, stores them to non-volatile storage, and publishes
# metadata on the cFS Software Bus.

project(BAC_CAM C)

set(APP_SRC_FILES
    fsw/src/bac_cam_app.c
)

set(APP_TABLE_FILES)

add_cfe_app(bac_cam ${APP_SRC_FILES})

target_include_directories(bac_cam PUBLIC
    fsw/src
)

# libcamera will be provided by the Yocto sysroot
# For native builds, link against a stub or skip camera functions
