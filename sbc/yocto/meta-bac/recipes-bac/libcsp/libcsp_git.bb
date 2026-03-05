# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — libcsp recipe for Yocto
#
# Builds libcsp (CubeSat Space Protocol) with SocketCAN support
# for the CM5 SBC Linux image.

SUMMARY = "CubeSat Space Protocol (CSP) library"
HOMEPAGE = "https://github.com/libcsp/libcsp"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=0a7d2a1e2f3e4e5b0f7a7c6d8b9e0f1a"

SRC_URI = "git://github.com/libcsp/libcsp.git;protocol=https;branch=develop"
SRCREV = "aceef30a"

S = "${WORKDIR}/git"

DEPENDS = ""

inherit meson pkgconfig

# Enable SocketCAN interface, disable others
EXTRA_OEMESON = " \
    -Denable_can_socketcan=true \
    -Denable_if_kiss=false \
    -Denable_if_zmqhub=false \
    -Ddefault_library=shared \
"

# Install shared library and headers
do_install:append() {
    # Headers are needed by F Prime CspBridge component
    install -d ${D}${includedir}
    cp -r ${S}/include/csp ${D}${includedir}/
}

FILES:${PN} = "${libdir}/libcsp.so*"
FILES:${PN}-dev = "${includedir}/csp"
