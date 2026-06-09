# SPDX-License-Identifier: Apache-2.0
#
# Override the meta-rauc example rauc-conf with the BAC CM5 configuration:
# our system.conf (firmware/tryboot A/B, bootloader=custom) and the dev keyring
# (keyring.pem, installed to /etc/rauc/keyring.pem). Also pull in the custom
# firmware backend and the tools it calls at runtime (vcmailbox from raspi-utils,
# fdtget from dtc-misc).
FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
RAUC_KEYRING_FILE = "keyring.pem"
RDEPENDS:${PN} += "rauc-rpi-firmware-backend raspi-utils dtc-misc bash"
