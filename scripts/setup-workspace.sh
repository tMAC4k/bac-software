#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Initialize the West workspace for BAC flight software development.
#
# This script creates an in-repo West workspace by running `west init -l`
# against flight-segment/ (the manifest path), then pulls Zephyr and all
# required modules (hal_stm32, cmsis, picolibc, mbedtls, libcsp) pinned to
# the revisions declared in flight-segment/west.yml.
#
# The downloaded trees (zephyr/, modules/, .west/) are already covered by
# .gitignore at the repo root.
#
# Prerequisites:
#   pip install west       (or: pipx install west)
#
# After this script finishes, build with:
#   west build -b <board> flight-segment/app
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO_ROOT"

echo "Checking prerequisites..."

command -v west >/dev/null 2>&1 || {
    echo "ERROR: west not found. Install with: pip install west"
    exit 1
}

if [ ! -f flight-segment/west.yml ]; then
    echo "ERROR: flight-segment/west.yml not found. Run this script from a clean clone of bac-software."
    exit 1
fi

if [ -d .west ]; then
    echo "West workspace already initialized (.west/ exists). Skipping init."
else
    echo "Initializing West workspace with flight-segment/ as manifest path..."
    west init -l flight-segment
fi

echo "Fetching Zephyr and modules (this may take several minutes on first run)..."
west update

echo ""
echo "Workspace ready. Build with:"
echo "  west build -b <board> flight-segment/app"
echo ""
echo "Available boards:"
echo "  weact_stm32f405_core          WeAct STM32F405RGT6 core board"
echo "  sparkfun_micromod_stm32f405   SparkFun MicroMod STM32F405"
