# SPDX-License-Identifier: Apache-2.0
#
# RAUC update bundle for the BAC CM5 (rootfs A/B OTA). The boot/firmware
# partitions are static (config.txt [boot_partition] conditional selects the
# per-slot cmdline), so the bundle only ships the rootfs; RAUC installs it into
# the inactive slot and the custom firmware backend flips autoboot.txt (tryboot).
SUMMARY = "BAC CubeSat CM5 RAUC update bundle (rootfs A/B)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

inherit bundle

RAUC_BUNDLE_COMPATIBLE = "bac-cm5-carrier"
RAUC_BUNDLE_VERSION = "v2-${DATETIME}"
RAUC_BUNDLE_VERSION[vardepsexclude] = "DATETIME"
RAUC_BUNDLE_FORMAT = "plain"

RAUC_BUNDLE_SLOTS = "rootfs"
RAUC_SLOT_rootfs = "core-image-minimal"
RAUC_SLOT_rootfs[fstype] = "ext4"

RAUC_KEY_FILE = "${THISDIR}/files/keys/ca.key.pem"
RAUC_CERT_FILE = "${THISDIR}/files/keys/ca.cert.pem"
