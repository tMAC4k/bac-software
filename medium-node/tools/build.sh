#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
MEDIUM_DIR=$(cd -- "$SCRIPT_DIR/.." && pwd)
REFERENCE_DIR="$MEDIUM_DIR/.workspace/fprime-zephyr-reference"

if [[ ! -x "$REFERENCE_DIR/fprime-venv/bin/fprime-util" ]]; then
    "$SCRIPT_DIR/setup.sh"
fi

cd "$REFERENCE_DIR"
source fprime-venv/bin/activate
export ZEPHYR_BASE="$REFERENCE_DIR/lib/zephyr-workspace/zephyr"

if [[ -f build-fprime-automatic-zephyr/CMakeCache.txt ]] &&
   ! grep -Fq "ZEPHYR_BASE:PATH=$ZEPHYR_BASE" build-fprime-automatic-zephyr/CMakeCache.txt; then
    echo "Removing a build cache created with a different Zephyr workspace"
    fprime-util purge -f
fi

if [[ ! -f build-fprime-automatic-zephyr/CMakeCache.txt ]]; then
    fprime-util generate
fi

fprime-util build

echo "Firmware: $REFERENCE_DIR/build-fprime-automatic-zephyr/zephyr/zephyr.elf"
