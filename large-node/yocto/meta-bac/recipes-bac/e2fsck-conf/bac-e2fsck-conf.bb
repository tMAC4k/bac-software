# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — install /etc/e2fsck.conf so the RTC-less CM5 does not drop to
# emergency.target when e2fsck flags the rootfs timestamp as "in the future".
# See files/e2fsck.conf for the full rationale.

SUMMARY = "e2fsck config for the RTC-less CM5 (broken_system_clock)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

SRC_URI = "file://e2fsck.conf"

do_install() {
    install -d ${D}${sysconfdir}
    install -m 0644 ${WORKDIR}/e2fsck.conf ${D}${sysconfdir}/e2fsck.conf
}

FILES:${PN} = "${sysconfdir}/e2fsck.conf"

# e2fsck.conf is read by e2fsck (e2fsprogs-e2fsck), pulled in via the rootfs.
RDEPENDS:${PN} = "e2fsprogs-e2fsck"
