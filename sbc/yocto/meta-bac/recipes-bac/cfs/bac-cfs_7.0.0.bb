# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — NASA cFS build recipe
#
# Builds the BAC mission cFS (cFE + OSAL + PSP + apps) for the CM5.

SUMMARY = "NASA Core Flight System for BAC CubeSat SBC"
HOMEPAGE = "https://github.com/nasa/cFS"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

DEPENDS = "libcsp"

# Source comes from the bac-software monorepo (sbc/cfs/)
# In a real build this would point to the repo or use externalsrc
SRC_URI = ""

inherit cmake

# Point CMake to the BAC cFS workspace
S = "${WORKDIR}/cfs"

EXTRA_OECMAKE = " \
    -DCMAKE_BUILD_TYPE=Release \
    -DMISSION_DEFS=${S}/defs \
"

# cFS installs to /exe — remap to standard paths
do_install() {
    install -d ${D}${bindir}
    install -d ${D}${libdir}/cfs
    install -d ${D}${sysconfdir}/cfs

    # Core executable
    install -m 0755 ${B}/native/default_cpu1/core-cpu1 ${D}${bindir}/cfs-core

    # Application shared objects
    install -m 0644 ${B}/native/default_cpu1/cf/*.so ${D}${libdir}/cfs/ || true

    # Startup script
    install -m 0644 ${S}/defs/cpu1_cfe_es_startup.scr ${D}${sysconfdir}/cfs/
}

FILES:${PN} = " \
    ${bindir}/cfs-core \
    ${libdir}/cfs/*.so \
    ${sysconfdir}/cfs/* \
"
