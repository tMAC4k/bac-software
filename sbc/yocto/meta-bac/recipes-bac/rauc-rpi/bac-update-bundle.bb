# SPDX-License-Identifier: MIT
#
# RAUC update bundle for the BAC CM5 (A/B OTA). Ships BOTH the rootfs and the
# boot/firmware partition (kernel, dtbs, overlays, config.txt, cmdline), so a
# kernel or boot-config change is delivered over the air with A/B rollback, not
# just rootfs changes. RAUC installs each into the matching inactive slot
# (rootfs.N + its parented firmware.N) and the custom firmware backend flips
# autoboot.txt (tryboot). See bac-bootfs.bb for how the vfat image is built.
SUMMARY = "BAC CubeSat CM5 RAUC update bundle (rootfs + firmware A/B)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

inherit bundle

RAUC_BUNDLE_COMPATIBLE = "bac-cm5-carrier"
RAUC_BUNDLE_VERSION = "v2-${DATETIME}"
RAUC_BUNDLE_VERSION[vardepsexclude] = "DATETIME"
RAUC_BUNDLE_FORMAT = "plain"

RAUC_BUNDLE_SLOTS = "rootfs firmware"
RAUC_SLOT_rootfs = "core-image-minimal"
RAUC_SLOT_rootfs[fstype] = "ext4"

# Boot/firmware slot: the vfat image built by bac-bootfs.bb (kernel, dtbs,
# overlays, config.txt, cmdline). RAUC writes it raw to the inactive firmware
# slot (system.conf: slot.firmware.{0,1}, type=vfat, parented to rootfs.{0,1}).
# type "boot": meta-rauc depends on the recipe's do_deploy (bac-bootfs is a plain
# deploy recipe, not an OE image, so it has no do_image_complete) and packs the
# [file] artifact verbatim (no ".img" suffix, unlike type "file"). How RAUC
# installs it is governed by the target slot type (vfat) in system.conf.
RAUC_SLOT_firmware = "bac-bootfs"
RAUC_SLOT_firmware[type] = "boot"
RAUC_SLOT_firmware[file] = "bac-bootfs.vfat"

RAUC_KEY_FILE = "${THISDIR}/files/keys/ca.key.pem"
RAUC_CERT_FILE = "${THISDIR}/files/keys/ca.cert.pem"
