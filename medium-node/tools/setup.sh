#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
MEDIUM_DIR=$(cd -- "$SCRIPT_DIR/.." && pwd)
REFERENCE_DIR="$MEDIUM_DIR/.workspace/fprime-zephyr-reference"
REFERENCE_URL="https://github.com/fprime-community/fprime-zephyr-reference.git"
REFERENCE_COMMIT="ab78c44"
PATCH_FILE="$MEDIUM_DIR/patches/fprime-zephyr-reference-stm32h743.patch"

mkdir -p "$(dirname -- "$REFERENCE_DIR")"

if [[ ! -d "$REFERENCE_DIR/.git" ]]; then
    git clone "$REFERENCE_URL" "$REFERENCE_DIR"
fi

cd "$REFERENCE_DIR"

if [[ $(git rev-parse HEAD) != $(git rev-parse "$REFERENCE_COMMIT^{commit}" 2>/dev/null || true) ]]; then
    if [[ -n $(git status --short) ]]; then
        echo "Cannot switch the managed reference while it has local changes: $REFERENCE_DIR" >&2
        exit 1
    fi
    if ! git cat-file -e "$REFERENCE_COMMIT^{commit}" 2>/dev/null; then
        git fetch origin devel
    fi
    git checkout --detach "$REFERENCE_COMMIT"
fi

git submodule update --init --recursive

if git apply --reverse --check --unidiff-zero "$PATCH_FILE" >/dev/null 2>&1; then
    echo "STM32H743 simulation patch already applied"
elif git apply --check --unidiff-zero "$PATCH_FILE"; then
    git apply --unidiff-zero "$PATCH_FILE"
else
    echo "The STM32H743 patch does not apply cleanly to $REFERENCE_DIR" >&2
    exit 1
fi

if [[ ! -x fprime-venv/bin/python ]]; then
    python3 -m venv fprime-venv
fi

source fprime-venv/bin/activate
export ZEPHYR_BASE="$REFERENCE_DIR/lib/zephyr-workspace/zephyr"
python -m pip install --upgrade pip
python -m pip install -r requirements.txt

RENODE_BIN=$(command -v renode || true)
if [[ -z "$RENODE_BIN" ]]; then
    echo "Renode is not on PATH. Install it before running the simulation test." >&2
    exit 1
fi

RENODE_ROOT=$(cd -- "$(dirname -- "$(readlink -f "$RENODE_BIN")")" && pwd)
python -m pip install -r "$RENODE_ROOT/tests/requirements.txt"

west update
west zephyr-export

echo "Medium-node F Prime/Zephyr workspace is ready: $REFERENCE_DIR"
