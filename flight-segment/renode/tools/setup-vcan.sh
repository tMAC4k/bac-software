#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — Setup virtual CAN interface for Renode SocketCAN bridge
#
# Creates a vcan0 interface on the host Linux system.
# Required for dual-node-socketcan.resc and SBC integration testing.
#
# Usage:
#   sudo ./setup-vcan.sh         # create vcan0
#   sudo ./setup-vcan.sh vcan1   # create custom name
#   sudo ./setup-vcan.sh --down  # remove vcan0

set -euo pipefail

IFACE="${1:-vcan0}"

if [ "$IFACE" = "--down" ]; then
    IFACE="vcan0"
    echo "Removing $IFACE..."
    ip link set down "$IFACE" 2>/dev/null || true
    ip link delete "$IFACE" 2>/dev/null || true
    echo "Done."
    exit 0
fi

# Load vcan kernel module
if ! lsmod | grep -q "^vcan"; then
    echo "Loading vcan kernel module..."
    modprobe vcan
fi

# Create interface if it doesn't exist
if ! ip link show "$IFACE" &>/dev/null; then
    echo "Creating $IFACE..."
    ip link add dev "$IFACE" type vcan
fi

# Bring it up
ip link set up "$IFACE"

echo "Virtual CAN interface ready:"
ip -details link show "$IFACE"
echo ""
echo "Monitor traffic:  candump $IFACE"
echo "Wireshark:        wireshark -i $IFACE"
