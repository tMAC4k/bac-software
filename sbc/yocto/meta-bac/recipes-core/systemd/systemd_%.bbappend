# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — ensure systemd-networkd and systemd-resolved are built into
# systemd so the SBC can use them for static addressing and CAN bring-up.

PACKAGECONFIG:append = " networkd resolved"
