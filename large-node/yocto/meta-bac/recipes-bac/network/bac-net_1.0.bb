# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — SBC network configuration.
#
# Static addressing for the BAC LAN, CAN bus bring-up, and WiFi:
#   - eth0:  192.168.3.165/24 (primary, default gateway)
#   - wlan0: 192.168.3.167/24 (associates to the configured AP)
#   - can0:  brought up at 500 kbps (matches the MCU CAN configuration)
#
# Networking is handled by systemd-networkd + wpa_supplicant. WiFi credentials
# are NOT stored in the rootfs: the supplicant config at
# /etc/wpa_supplicant/wpa_supplicant-wlan0.conf is a symlink to
# /data/wpa_supplicant-wlan0.conf (persistent partition), which is seeded from a
# placeholder template on first boot. Each developer populates that file with
# their own SSID/PSK; it survives OTA updates and never enters git.

SUMMARY = "BAC CubeSat SBC network configuration (static IP, CAN, WiFi)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

SRC_URI = " \
    file://10-eth0.network \
    file://20-wlan0.network \
    file://30-can0.network \
    file://wpa_supplicant-wlan0.conf.example \
    file://bac-net-data.conf \
"

RDEPENDS:${PN} = "wpa-supplicant"

do_install() {
    install -d ${D}${sysconfdir}/systemd/network
    install -m 0644 ${WORKDIR}/10-eth0.network  ${D}${sysconfdir}/systemd/network/
    install -m 0644 ${WORKDIR}/20-wlan0.network ${D}${sysconfdir}/systemd/network/
    install -m 0644 ${WORKDIR}/30-can0.network  ${D}${sysconfdir}/systemd/network/

    # WiFi credentials live on the persistent /data partition, NOT in the rootfs.
    # Ship a placeholder template; tmpfiles (bac-net-data.conf) copies it to
    # /data/wpa_supplicant-wlan0.conf on first boot for the developer to fill in.
    install -d ${D}${datadir}/bac
    install -m 0644 ${WORKDIR}/wpa_supplicant-wlan0.conf.example \
        ${D}${datadir}/bac/wpa_supplicant-wlan0.conf.example

    install -d ${D}${nonarch_libdir}/tmpfiles.d
    install -m 0644 ${WORKDIR}/bac-net-data.conf ${D}${nonarch_libdir}/tmpfiles.d/bac-net-data.conf

    # wpa_supplicant@wlan0 reads /etc/wpa_supplicant/wpa_supplicant-wlan0.conf;
    # symlink it to the /data copy so credentials are never baked into the rootfs.
    # The /data copy is seeded by tmpfiles before wpa_supplicant starts.
    install -d ${D}${sysconfdir}/wpa_supplicant
    ln -sf /data/wpa_supplicant-wlan0.conf \
        ${D}${sysconfdir}/wpa_supplicant/wpa_supplicant-wlan0.conf

    # Enable wpa_supplicant@wlan0 at BUILD time so WiFi associates on the very
    # first boot. A first-boot `systemctl enable` (postinst below) only creates
    # the symlink, which takes effect on the *next* boot, so a freshly flashed
    # image would come up without WiFi until rebooted once. Baking the
    # multi-user.target.wants symlink here avoids that. (WantedBy=multi-user.target)
    install -d ${D}${sysconfdir}/systemd/system/multi-user.target.wants
    ln -sf ${systemd_system_unitdir}/wpa_supplicant@.service \
        ${D}${sysconfdir}/systemd/system/multi-user.target.wants/wpa_supplicant@wlan0.service
}

# Belt-and-suspenders: also enable on first boot. systemd-networkd/resolved are
# enabled by default in the image; wpa_supplicant@wlan0 is handled at build time
# above, so this is just a no-op safety net.
pkg_postinst_ontarget:${PN} () {
    systemctl enable systemd-networkd.service systemd-resolved.service wpa_supplicant@wlan0.service || true
}

FILES:${PN} = " \
    ${sysconfdir}/systemd/network \
    ${datadir}/bac/wpa_supplicant-wlan0.conf.example \
    ${nonarch_libdir}/tmpfiles.d/bac-net-data.conf \
    ${sysconfdir}/wpa_supplicant/wpa_supplicant-wlan0.conf \
    ${sysconfdir}/systemd/system/multi-user.target.wants/wpa_supplicant@wlan0.service \
"
