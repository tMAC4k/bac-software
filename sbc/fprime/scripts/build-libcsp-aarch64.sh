#!/bin/sh
# Cross-compile libcsp (CSP v2) for aarch64 and install it where the CspBridge
# component expects it: sbc/fprime/lib/libcsp-aarch64/ (libcsp.a + headers).
#
# The CspBridge CMakeLists links that static lib and compiles can_socketcan.c
# straight from the libcsp source tree, so BOTH must be present before an
# aarch64 cross-build of BacSbc:
#
#   1. libcsp SOURCE at <repo>/modules/lib/libcsp
#      It is a West module (flight-segment/west.yml). Populate it once with:
#          scripts/setup-workspace.sh      # west init -l flight-segment && west update
#
#   2. libcsp cross-built install at sbc/fprime/lib/libcsp-aarch64 (this script).
#
# Both trees are gitignored build inputs/outputs, never committed.
#
# Toolchain: the ARM GNU A-profile toolchain (aarch64-none-linux-gnu), same one
# the BacSbc cross-build and the bac-fprime Yocto recipe use. Point ARM_TOOLS_PATH
# at it (default /opt/toolchains).
#
# Usage:
#   [ARM_TOOLS_PATH=/opt/toolchains] sbc/fprime/scripts/build-libcsp-aarch64.sh
set -e

ARM_TOOLS_PATH="${ARM_TOOLS_PATH:-/opt/toolchains}"
CC="${ARM_TOOLS_PATH}/bin/aarch64-none-linux-gnu-gcc"

# Resolve repo paths from this script's location (sbc/fprime/scripts).
HERE="$(cd "$(dirname "$0")" && pwd)"
FPRIME_DIR="$(cd "$HERE/.." && pwd)"            # sbc/fprime
REPO_ROOT="$(cd "$FPRIME_DIR/../.." && pwd)"    # repo root
SRC="$REPO_ROOT/modules/lib/libcsp"
BUILD="$SRC/build-aarch64"
PREFIX="$FPRIME_DIR/lib/libcsp-aarch64"

command -v meson >/dev/null 2>&1 || { echo "ERROR: meson not found. Install it: pip install meson ninja"; exit 1; }
[ -x "$CC" ] || { echo "ERROR: aarch64 compiler not found at $CC. Set ARM_TOOLS_PATH to your ARM GNU toolchain."; exit 1; }
[ -f "$SRC/meson.build" ] || { echo "ERROR: libcsp source not found at $SRC. Run scripts/setup-workspace.sh first (West)."; exit 1; }

# Meson cross file for the ARM GNU aarch64 toolchain.
CROSS="$(mktemp)"
trap 'rm -f "$CROSS"' EXIT
cat > "$CROSS" <<EOF
[binaries]
c = '${ARM_TOOLS_PATH}/bin/aarch64-none-linux-gnu-gcc'
ar = '${ARM_TOOLS_PATH}/bin/aarch64-none-linux-gnu-ar'
strip = '${ARM_TOOLS_PATH}/bin/aarch64-none-linux-gnu-strip'
[host_machine]
system = 'linux'
cpu_family = 'aarch64'
cpu = 'aarch64'
endian = 'little'
EOF

echo "Cross-compiling libcsp (CSP v2, static) for aarch64..."
echo "  source : $SRC"
echo "  prefix : $PREFIX"
rm -rf "$BUILD"
meson setup "$BUILD" "$SRC" \
    --cross-file="$CROSS" \
    -Ddefault_library=static \
    -Dversion=2 \
    -Dprefix="$PREFIX"
meson compile -C "$BUILD"
meson install -C "$BUILD"

echo "Done:"
echo "  $PREFIX/lib/libcsp.a"
echo "  $PREFIX/include/csp/"
