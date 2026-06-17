# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — Kernel configuration fragments for CM5 carrier board
#
# Enables CAN bus (MCP251xFD), I2C sensors, and CSI camera support
# in the Raspberry Pi kernel.

FILESEXTRAPATHS:prepend := "${THISDIR}/files:"

SRC_URI += "file://bac-can.cfg"
SRC_URI += "file://bac-sensors.cfg"
SRC_URI += "file://bac-camera.cfg"
SRC_URI += "file://squashfs.cfg"
