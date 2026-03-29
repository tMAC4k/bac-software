#!/bin/bash
# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — Coverity Scan submission script
#
# Runs a Coverity-instrumented build of the flight-segment firmware
# and submits the results to Coverity Scan for deep static analysis.
#
# Prerequisites:
#   1. Coverity Build Tool installed (cov-analysis)
#      Download: https://scan.coverity.com/download
#   2. COVERITY_TOKEN environment variable set (project token from scan.coverity.com)
#   3. Zephyr SDK and west configured
#
# Usage:
#   export COVERITY_TOKEN=<your-project-token>
#   ./scripts/coverity-scan.sh [board] [overlay]
#
# Examples:
#   ./scripts/coverity-scan.sh                              # default: stm32f405_core, node_a
#   ./scripts/coverity-scan.sh micromod_stm32f405 node_a    # MicroMod board
#   ./scripts/coverity-scan.sh stm32f405_core weact_t2_server  # specific test config

set -euo pipefail

BOARD="${1:-stm32f405_core}"
OVERLAY="${2:-node_a}"
PROJECT_NAME="buildacubesat"
PROJECT_EMAIL="login+uvdhrymp@buildacubesat.space"
BUILD_DIR="flight-segment/app/build_coverity"
COV_DIR="cov-int"

# --- Validate prerequisites ---

if ! command -v cov-build &> /dev/null; then
    echo "Error: cov-build not found."
    echo "Download Coverity Build Tool from: https://scan.coverity.com/download"
    echo "Extract and add to PATH."
    exit 1
fi

if [ -z "${COVERITY_TOKEN:-}" ]; then
    echo "Error: COVERITY_TOKEN not set."
    echo "Get it from: https://scan.coverity.com/projects/${PROJECT_NAME}/builds/new"
    exit 1
fi

if ! command -v west &> /dev/null; then
    echo "Error: west not found. Activate Zephyr environment first."
    exit 1
fi

# --- Configure Coverity for ARM cross-compiler ---

echo "=== Configuring Coverity for ARM toolchain ==="

ZEPHYR_SDK="${ZEPHYR_SDK_INSTALL_DIR:-${HOME}/zephyr-sdk-0.17.0}"
ARM_GCC="${ZEPHYR_SDK}/arm-zephyr-eabi/bin/arm-zephyr-eabi-gcc"

if [ ! -f "${ARM_GCC}" ]; then
    echo "Error: ARM GCC not found at ${ARM_GCC}"
    echo "Set ZEPHYR_SDK_INSTALL_DIR to your Zephyr SDK path."
    exit 1
fi

cov-configure --compiler "${ARM_GCC}" --comptype gcc --template

# --- Clean build ---

echo "=== Building with Coverity instrumentation ==="
echo "Board: ${BOARD}"
echo "Overlay: ${OVERLAY}.conf"

rm -rf "${BUILD_DIR}" "${COV_DIR}"

cd flight-segment

cov-build --dir "../${COV_DIR}" \
    west build -b "${BOARD}" app \
        -d "app/build_coverity" \
        -- -DOVERLAY_CONFIG="${OVERLAY}.conf" \
           -DPython3_EXECUTABLE="$(which python3)" \
           -DWEST_PYTHON="$(which python3)"

cd ..

# --- Verify capture ---

if [ ! -d "${COV_DIR}" ] || [ ! -f "${COV_DIR}/build-log.txt" ]; then
    echo "Error: Coverity build did not produce output."
    exit 1
fi

if ! cov-manage-emit --dir "${COV_DIR}" list 2>/dev/null | grep -q "emit"; then
    echo "Error: No compilation units captured."
    exit 1
fi

echo "=== Coverity capture verified ==="

# --- Package and submit ---

echo "=== Packaging results ==="
tar czf bac-coverity.tgz "${COV_DIR}"
SIZE=$(du -h bac-coverity.tgz | cut -f1)
echo "Archive: bac-coverity.tgz (${SIZE})"

echo "=== Submitting to Coverity Scan ==="
VERSION=$(git describe --tags --always 2>/dev/null || echo "dev")
DESCRIPTION="BAC flight-segment ${BOARD} @ ${VERSION}"

curl --fail-with-body --show-error \
     --form token="${COVERITY_TOKEN}" \
     --form email="${PROJECT_EMAIL}" \
     --form file=@bac-coverity.tgz \
     --form version="${VERSION}" \
     --form description="${DESCRIPTION}" \
     "https://scan.coverity.com/builds?project=${PROJECT_NAME}"

echo ""
echo "=== Done ==="
echo "Results will be available at:"
echo "  https://scan.coverity.com/projects/${PROJECT_NAME}"
echo ""
echo "Note: Analysis takes 15-30 minutes. Free tier allows ~2 builds/day."

# --- Cleanup ---
rm -f bac-coverity.tgz
rm -rf "${COV_DIR}"
