#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
MEDIUM_DIR=$(cd -- "$SCRIPT_DIR/.." && pwd)
REFERENCE_DIR="$MEDIUM_DIR/.workspace/fprime-zephyr-reference"
ELF="$REFERENCE_DIR/build-fprime-automatic-zephyr/zephyr/zephyr.elf"

RENODE_TEST=$(command -v renode-test || true)
if [[ -z "$RENODE_TEST" ]]; then
    echo "renode-test is not on PATH." >&2
    exit 1
fi

if [[ ! -f "$ELF" ]]; then
    "$SCRIPT_DIR/build.sh"
fi

source "$REFERENCE_DIR/fprime-venv/bin/activate"
cd "$MEDIUM_DIR"
exec "$RENODE_TEST" renode/tests/boot.robot
