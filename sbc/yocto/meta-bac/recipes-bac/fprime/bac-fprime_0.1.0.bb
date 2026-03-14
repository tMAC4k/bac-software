# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — NASA F Prime build recipe
#
# Builds the BAC SBC F Prime deployment (BacSbc) for the CM5.
# Components: CspBridge, HkCollector, CamCapture + framework components.

SUMMARY = "NASA F Prime flight software for BAC CubeSat SBC"
HOMEPAGE = "https://github.com/nasa/fprime"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

DEPENDS = "libcsp"

# Source comes from the bac-software monorepo (sbc/fprime/)
# In a real build this would point to the repo or use externalsrc
SRC_URI = ""

inherit cmake

# Point CMake to the BAC F Prime project
S = "${WORKDIR}/fprime"

EXTRA_OECMAKE = " \
    -DCMAKE_BUILD_TYPE=Release \
    -DFPRIME_FRAMEWORK_PATH=${S}/lib/fprime \
"

# F Prime installs to bin/ — remap to standard paths
do_install() {
    install -d ${D}${bindir}
    install -d ${D}${sysconfdir}/fprime

    # BacSbc deployment binary
    if [ -f ${B}/bin/BacSbc ]; then
        install -m 0755 ${B}/bin/BacSbc ${D}${bindir}/bac-sbc
    fi

    # F Prime dictionary (for fprime-gds)
    if [ -f ${B}/BacSbc/Top/BacSbcTopologyAppDictionary.xml ]; then
        install -m 0644 ${B}/BacSbc/Top/BacSbcTopologyAppDictionary.xml \
            ${D}${sysconfdir}/fprime/
    fi
}

FILES:${PN} = " \
    ${bindir}/bac-sbc \
    ${sysconfdir}/fprime/* \
"
