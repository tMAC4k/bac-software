# SPDX-License-Identifier: Apache-2.0
#
# Write a deterministic /etc/fstab at the very end of rootfs creation. This
# overrides any stale or duplicate entries (e.g. /data on p5, /home on p6 from a
# previous A/B wks layout) that otherwise drop the CM5 to emergency mode when
# those partitions are absent in a single-rootfs image. /boot uses nofail so a
# missing or unexpected boot partition never forces emergency mode.
bac_fix_fstab() {
    cat > ${IMAGE_ROOTFS}${sysconfdir}/fstab <<'FSTAB_EOF'
# BAC CubeSat SBC fstab. The active rootfs is /dev/root (kernel cmdline root=).
/dev/root            /                    auto       defaults              1  1
proc                 /proc                proc       defaults              0  0
devpts               /dev/pts             devpts     mode=0620,ptmxmode=0666,gid=5      0  0
tmpfs                /run                 tmpfs      mode=0755,nodev,nosuid,strictatime 0  0
tmpfs                /var/volatile        tmpfs      defaults              0  0
/dev/mmcblk0p1       /boot                vfat       defaults,nofail       0  2
/dev/mmcblk0p7       /data                ext4       defaults,nofail       0  2
FSTAB_EOF
}
ROOTFS_POSTPROCESS_COMMAND += "bac_fix_fstab;"
