# SPDX-License-Identifier: Apache-2.0
#
# The BAC carrier's CAN controller is an MCP251863 (mcp251xfd family), which needs
# the mcp251xfd.dtbo overlay. meta-raspberrypi's kernel deploy ships the older
# mcp2515 overlays but NOT mcp251xfd, so `dtoverlay=mcp251xfd` in config.txt has
# no .dtbo to load and can0 never appears (issue #71). The Raspberry Pi firmware
# package (rpi-bootfiles) carries the prebuilt overlay, from the same source and
# version (RPIFW_DATE) as the boot firmware that applies it. Deploy it to
# DEPLOY_DIR_IMAGE so IMAGE_BOOT_FILES can place it on the boot partition; see
# IMAGE_BOOT_FILES:append in conf/machine/bac-cm5-carrier.conf. Both the wic
# (initial flash) and bac-bootfs (RAUC OTA) consume IMAGE_BOOT_FILES, so this
# single source keeps them in sync.

do_deploy:append() {
    install -m 0644 ${S}/overlays/mcp251xfd.dtbo ${DEPLOYDIR}/mcp251xfd.dtbo
}
