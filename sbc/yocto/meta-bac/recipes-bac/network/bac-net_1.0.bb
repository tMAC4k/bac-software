# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — SBC network configuration.
#
# Static addressing for the BAC LAN, CAN bus bring-up, and WiFi credentials:
#   - eth0:  192.168.3.165/24 (primary, default gateway)
#   - wlan0: 192.168.3.167/24 (associates to the configured AP)
#   - can0:  brought up at 500 kbps (matches the MCU CAN configuration)
#
# Networking is handled by systemd-networkd + wpa_supplicant.

SUMMARY = "BAC CubeSat SBC network configuration (static IP, CAN, WiFi)"
LICENSE = "Apache-2.0"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/Apache-2.0;md5=89aea4e17d99a7cacdbeed46a0096b10"

SRC_URI = " \
    file://10-eth0.network \
    file://20-wlan0.network \
    file://30-can0.network \
    file://wpa_supplicant-wlan0.conf \
"

RDEPENDS:${PN} = "wpa-supplicant"

do_install() {
    install -d ${D}${sysconfdir}/systemd/network
    install -m 0644 ${WORKDIR}/10-eth0.network  ${D}${sysconfdir}/systemd/network/
    install -m 0644 ${WORKDIR}/20-wlan0.network ${D}${sysconfdir}/systemd/network/
    install -m 0644 ${WORKDIR}/30-can0.network  ${D}${sysconfdir}/systemd/network/

    install -d ${D}${sysconfdir}/wpa_supplicant
    install -m 0600 ${WORKDIR}/wpa_supplicant-wlan0.conf ${D}${sysconfdir}/wpa_supplicant/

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
    ${sysconfdir}/wpa_supplicant \
    ${sysconfdir}/systemd/system/multi-user.target.wants/wpa_supplicant@wlan0.service \
"
