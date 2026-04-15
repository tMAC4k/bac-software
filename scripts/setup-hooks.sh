#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Install pre-commit and pre-push hooks for BAC flight software.
#
# Prerequisites:
#   pip install pre-commit     (or: pipx install pre-commit)
#   apt install cppcheck       (or: brew install cppcheck)
#   apt install clang-tidy     (or: brew install llvm)
set -euo pipefail

echo "Checking prerequisites..."

command -v pre-commit >/dev/null 2>&1 || {
    echo "ERROR: pre-commit not found. Install with: pip install pre-commit"
    exit 1
}

command -v cppcheck >/dev/null 2>&1 || {
    echo "ERROR: cppcheck not found. Install for static analysis."
    echo "  apt install cppcheck  OR  brew install cppcheck"
    exit 1
}

command -v clang-tidy >/dev/null 2>&1 || {
    echo "ERROR: clang-tidy not found. Install for CERT-C / bugprone checks."
    echo "  apt install clang-tidy  OR  brew install llvm"
    exit 1
}

pre-commit install
pre-commit install --hook-type pre-push
echo "Hooks installed."
