# SPDX-License-Identifier: Apache-2.0
#
# Deploys autoboot.txt and the per-slot cmdline files so wic copies them onto
# the FAT boot partitions. The RPi firmware reads autoboot.txt from p1 and boots
# boot_partition=2/3 (RAUC A/B); config.txt's [boot_partition] conditional then
# selects cmdline-a.txt (root=p5) or cmdline-b.txt (root=p6).
SUMMARY = "BAC CM5 autoboot.txt + per-slot cmdlines for RPi firmware A/B (tryboot)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

SRC_URI = " \
    file://autoboot.txt \
    file://cmdline-a.txt \
    file://cmdline-b.txt \
"

inherit deploy

do_install[noexec] = "1"

do_deploy() {
    install -d ${DEPLOYDIR}
    install -m 0644 ${WORKDIR}/autoboot.txt  ${DEPLOYDIR}/autoboot.txt
    install -m 0644 ${WORKDIR}/cmdline-a.txt ${DEPLOYDIR}/cmdline-a.txt
    install -m 0644 ${WORKDIR}/cmdline-b.txt ${DEPLOYDIR}/cmdline-b.txt
}
addtask deploy before do_build after do_compile
