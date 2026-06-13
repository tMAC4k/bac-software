# SPDX-License-Identifier: MIT
#
# RAUC custom bootloader backend for the Raspberry Pi firmware (autoboot.txt +
# tryboot). Installs the Rtone backend script that RAUC calls as
# bootloader-custom-backend (get/set primary, get/set state via vcmailbox).
#
# It is a plain shell script: skip configure/compile (the upstream Makefile only
# runs shellcheck/install, which we do not need), and just install the script.
SUMMARY = "RAUC custom bootloader backend for the Raspberry Pi firmware"
# LICENSE is the upstream Rtone backend's license; the recipe file itself is MIT.
LICENSE = "LGPL-2.1-only"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/LGPL-2.1-only;md5=1a6d268fd218675ffea8be556788b780"

SRC_URI = "git://github.com/Rtone/raspberrypi-firmware-rauc-bootloader-backend.git;protocol=https;branch=main"
SRCREV = "c8aa8ab78f9eb12c42d5b45f7d27c430bce8b7ef"
PV = "1.0+git"
S = "${WORKDIR}/git"

RDEPENDS:${PN} = "bash"

do_configure() {
    :
}

do_compile() {
    :
}

do_install() {
    install -d ${D}${libdir}/rauc/backend
    install -m 0755 ${S}/bootloader-custom-backend ${D}${libdir}/rauc/backend/raspberrypi-firmware
}

FILES:${PN} += "${libdir}/rauc/backend"
