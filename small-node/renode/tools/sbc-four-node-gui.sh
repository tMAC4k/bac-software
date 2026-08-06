#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)

export BAC_GUI_VARIANT=four-node
exec "$SCRIPT_DIR/sbc-eps-gui.sh" "$@"
