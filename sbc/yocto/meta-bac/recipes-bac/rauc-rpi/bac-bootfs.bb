# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat CM5 - boot/firmware partition image (vfat) for RAUC OTA.
#
# The RPi firmware loads the kernel, device trees, overlays, config.txt and the
# per-slot cmdline from a FAT boot/firmware partition (p2 = slot A, p3 = slot B),
# NOT from the ext4 rootfs. To make the kernel + boot config updatable over the
# air (issue #71 needed a kernel change: CONFIG_SPI_DW_MMIO for the RP1 SPI), the
# RAUC bundle must ship a firmware-slot image too, not just the rootfs.
#
# This recipe assembles exactly the same files wic's bootimg-partition writes to
# p1/p2/p3 by consuming the SAME ${IMAGE_BOOT_FILES} variable, so the OTA boot
# partition can never drift from a freshly flashed one. The output is a raw vfat
# filesystem image RAUC writes to the inactive firmware slot (system.conf marks
# slot.firmware.{0,1} type=vfat, parented to the matching rootfs slot).

SUMMARY = "BAC CM5 boot/firmware partition vfat image for RAUC OTA"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

inherit deploy nopackages

# Build for the machine (boot files are machine-specific), not allarch.
PACKAGE_ARCH = "${MACHINE_ARCH}"

DEPENDS += "dosfstools-native mtools-native"

# The boot files must be in DEPLOY_DIR_IMAGE before we assemble them. These are
# the same producers wic's do_image_wic depends on for IMAGE_BOOT_FILES.
do_deploy[depends] += " \
    virtual/kernel:do_deploy \
    rpi-bootfiles:do_deploy \
    rpi-config:do_deploy \
    bac-rauc-boot:do_deploy \
"

# Must match the wic boot/firmware partition size (wks: --size 128 => 128 MiB).
# Keep this in sync with wic/bac-cm5-rauc-fw.wks.in if the partition grows.
BAC_BOOTFS_SIZE_KB ?= "131072"

# Assemble the boot tree in Python: ${IMAGE_BOOT_FILES} contains "src;dest" pairs
# whose ';' would break bitbake's shell parser if expanded inside a sh function.
# Mirror wic's bootimg-partition token forms: "name" (-> root), "src;dest"
# (rename, may create overlays/), "dir/*" (glob -> root). shutil.copy follows the
# versioned symlinks in DEPLOY_DIR_IMAGE, copying the real file content.
python bac_assemble_bootfs() {
    import os, glob, shutil
    deploy = d.getVar('DEPLOY_DIR_IMAGE')
    bootfs = os.path.join(d.getVar('WORKDIR'), 'bootfs')
    if os.path.isdir(bootfs):
        shutil.rmtree(bootfs)
    os.makedirs(bootfs)
    for token in (d.getVar('IMAGE_BOOT_FILES') or '').split():
        if ';' in token:
            src, dest = token.split(';', 1)
            dst = os.path.join(bootfs, dest)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copy(os.path.join(deploy, src), dst)
        elif '*' in token:
            for f in glob.glob(os.path.join(deploy, token)):
                shutil.copy(f, os.path.join(bootfs, os.path.basename(f)))
        else:
            shutil.copy(os.path.join(deploy, token),
                        os.path.join(bootfs, os.path.basename(token)))
}
do_deploy[prefuncs] += "bac_assemble_bootfs"

do_deploy() {
    img="${DEPLOYDIR}/${PN}.vfat"
    rm -f "${img}"
    dd if=/dev/zero of="${img}" bs=1024 count=${BAC_BOOTFS_SIZE_KB}
    mkfs.vfat -n BACFW "${img}"
    # Copy the assembled tree (files + overlays/ subdir) into the image root.
    mcopy -i "${img}" -s ${WORKDIR}/bootfs/* ::/
}

addtask deploy before do_build after do_compile
