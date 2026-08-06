#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_ROOT=$(cd -- "$SCRIPT_DIR/../../.." && pwd)
VENV="$REPO_ROOT/.venv"
GUI_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/bac-renode-gui"
PACKAGE_CACHE="$GUI_ROOT/packages"
PACKAGE_ROOT="$GUI_ROOT/root"

for command_name in apt-get dpkg-deb; do
    if ! command -v "$command_name" >/dev/null 2>&1; then
        echo "Missing required command: $command_name" >&2
        exit 1
    fi
done

if [[ ! -x "$VENV/bin/python" ]]; then
    echo "Repository virtual environment not found at $VENV" >&2
    exit 1
fi

if ! "$VENV/bin/python" -c 'import websockify' >/dev/null 2>&1; then
    "$VENV/bin/python" -m pip install 'websockify==0.13.0'
fi

required_assets=(
    "$PACKAGE_ROOT/usr/lib/xorg/modules/drivers/dummy_drv.so"
    "$PACKAGE_ROOT/usr/bin/openbox"
    "$PACKAGE_ROOT/usr/bin/x11vnc"
    "$PACKAGE_ROOT/usr/share/novnc/vnc.html"
)

assets_ready=true
for asset in "${required_assets[@]}"; do
    if [[ ! -e "$asset" ]]; then
        assets_ready=false
        break
    fi
done

if [[ "$assets_ready" == false ]]; then
    mkdir -p "$PACKAGE_CACHE" "$PACKAGE_ROOT"
    packages=(
        xserver-xorg-video-dummy
        openbox
        libobrender32v5
        libobt2v5
        x11vnc
        libvncclient1
        libvncserver1
        novnc
        python3-novnc
    )

    (
        cd "$PACKAGE_CACHE"
        apt-get download "${packages[@]}"
        for package_file in ./*.deb; do
            dpkg-deb -x "$package_file" "$PACKAGE_ROOT"
        done
    )
fi

for asset in "${required_assets[@]}"; do
    if [[ ! -e "$asset" ]]; then
        echo "GUI dependency setup failed; missing $asset" >&2
        exit 1
    fi
done

echo "Renode web-GUI dependencies are ready in $GUI_ROOT"
