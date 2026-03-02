#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Install pre-commit and pre-push hooks for BAC flight software.
set -euo pipefail

pre-commit install
pre-commit install --hook-type pre-push
echo "Hooks installed."
