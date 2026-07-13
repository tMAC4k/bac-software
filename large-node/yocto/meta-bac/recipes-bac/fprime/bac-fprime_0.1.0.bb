# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — NASA F Prime flight software (BacSbc) packaging recipe.
#
# F Prime is cross-compiled OUTSIDE Yocto using the F Prime aarch64-linux
# toolchain (with libcsp/SocketCAN statically linked). This recipe packages
# the resulting prebuilt aarch64 binary into the image and autostarts it.
#
# Build the binary first (on the host):
#   cd large-node/fprime && export ARM_TOOLS_PATH=/opt/toolchains
#   fprime-util generate aarch64-linux && fprime-util build aarch64-linux

SUMMARY = "NASA F Prime flight software (BacSbc) for the BAC CubeSat SBC"
HOMEPAGE = "https://fprime.jpl.nasa.gov"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

# Location of the pre-cross-compiled BacSbc artifacts. TOPDIR is the bitbake
# build directory (yocto-bac/build); the bac-software repo sits next to
# yocto-bac. Override in local.conf if your layout differs.
BAC_FPRIME_BUILD ?= "${TOPDIR}/../../bac-software/large-node/fprime/build-artifacts/aarch64-linux/BacSbc"

SRC_URI = " \
    file://bac-sbc.service \
    file://bac-fprime-dirs.conf \
    file://bac-sbc.env.example \
"

inherit systemd
SYSTEMD_SERVICE:${PN} = "bac-sbc.service"
SYSTEMD_AUTO_ENABLE = "enable"

RDEPENDS:${PN} = "libstdc++"

# Prebuilt binary not produced by the Yocto toolchain: relax the linker-flags
# QA check (it uses the ARM GNU toolchain's defaults, not Yocto LDFLAGS).
INSANE_SKIP:${PN} += "ldflags"

# Nothing to fetch/configure/compile — just package the prebuilt artifact.
do_configure[noexec] = "1"
do_compile[noexec] = "1"

do_install() {
    if [ ! -f "${BAC_FPRIME_BUILD}/bin/BacSbc" ]; then
        bbfatal "BacSbc binary not found at ${BAC_FPRIME_BUILD}/bin/BacSbc — cross-compile it first (fprime-util build aarch64-linux)."
    fi

    install -d ${D}${bindir}
    install -m 0755 ${BAC_FPRIME_BUILD}/bin/BacSbc ${D}${bindir}/bac-sbc

    # The GDS needs the topology dictionary; a missing one is as fatal as a
    # missing binary, so fail the build instead of silently shipping without it.
    if [ ! -f "${BAC_FPRIME_BUILD}/dict/BacSbcTopologyDictionary.json" ]; then
        bbfatal "BacSbc topology dictionary not found at ${BAC_FPRIME_BUILD}/dict/BacSbcTopologyDictionary.json — cross-compile it first (fprime-util build aarch64-linux)."
    fi
    install -d ${D}${sysconfdir}/fprime
    install -m 0644 ${BAC_FPRIME_BUILD}/dict/BacSbcTopologyDictionary.json ${D}${sysconfdir}/fprime/

    install -d ${D}${systemd_system_unitdir}
    install -m 0644 ${WORKDIR}/bac-sbc.service ${D}${systemd_system_unitdir}/bac-sbc.service

    # /cf, /cf/images for F Prime data products (created at boot by systemd-tmpfiles)
    install -d ${D}${nonarch_libdir}/tmpfiles.d
    install -m 0644 ${WORKDIR}/bac-fprime-dirs.conf ${D}${nonarch_libdir}/tmpfiles.d/bac-fprime-dirs.conf

    # GDS config template, seeded to /data/bac-sbc.env on first boot (tmpfiles).
    install -d ${D}${datadir}/bac
    install -m 0644 ${WORKDIR}/bac-sbc.env.example ${D}${datadir}/bac/bac-sbc.env.example
}

FILES:${PN} = " \
    ${bindir}/bac-sbc \
    ${sysconfdir}/fprime \
    ${systemd_system_unitdir}/bac-sbc.service \
    ${nonarch_libdir}/tmpfiles.d/bac-fprime-dirs.conf \
    ${datadir}/bac/bac-sbc.env.example \
"
