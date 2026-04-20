#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Install pre-commit and pre-push hooks for BAC flight software.
#
# Prerequisites:
#   pip install pre-commit     (or: pipx install pre-commit)
#   apt install cppcheck       (or: brew install cppcheck)
#   apt install clang-tidy     (or: brew install llvm)
set -euo pipefail

STRICT_MODE=false

for arg in "$@"; do
    case "$arg" in
        --strict)
            STRICT_MODE=true
            ;;
        *)
            echo "ERROR: Unknown argument: $arg"
            echo "Usage: $0 [--strict]"
            exit 1
            ;;
    esac
done

warn_or_error() {
    local message="$1"
    local install_hint="$2"

    if [ "$STRICT_MODE" = true ]; then
        echo "ERROR: $message"
        echo "  $install_hint"
        exit 1
    fi

    echo "WARNING: $message"
    echo "  $install_hint"
}

echo "Checking prerequisites..."

command -v pre-commit >/dev/null 2>&1 || {
    echo "ERROR: pre-commit not found. Install with: pip install pre-commit"
    exit 1
}

command -v cppcheck >/dev/null 2>&1 || {
    warn_or_error "cppcheck not found. Install for static analysis." \
        "apt install cppcheck  OR  brew install cppcheck"
}

command -v clang-tidy >/dev/null 2>&1 || {
    warn_or_error "clang-tidy not found. Install for CERT-C / bugprone checks." \
        "apt install clang-tidy  OR  brew install llvm"
}

pre-commit install
pre-commit install --hook-type pre-push
echo "Hooks installed."
