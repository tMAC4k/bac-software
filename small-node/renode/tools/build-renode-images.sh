#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
small_node=$(cd -- "$script_dir/../.." && pwd)
repo_root=$(cd -- "$small_node/.." && pwd)

if [[ -x "$repo_root/.venv/bin/west" ]]; then
    west_cmd="$repo_root/.venv/bin/west"
    python_cmd="$repo_root/.venv/bin/python"
else
    west_cmd=$(command -v west)
    python_cmd=$(command -v python3)
fi

build_role() {
    local build_dir=$1
    local overlay=$2

    "$west_cmd" build -p always -b micromod_stm32f405 "$small_node/app" \
        -d "$small_node/app/$build_dir" -- \
        -DOVERLAY_CONFIG="$small_node/app/$overlay" \
        -DPython3_EXECUTABLE="$python_cmd"
}

build_role build_node_a node_a.conf
build_role build_node_b node_b.conf
build_role build_t2_a weact_t2_server.conf
build_role build_t2_b weact_t2_client.conf
build_role build_t3_a weact_t3_a.conf
build_role build_t3_b weact_t3_b.conf
build_role build_t4_a weact_t4_server.conf
build_role build_t4_b weact_t4_client.conf
build_role build_t5_a weact_t5_a.conf
build_role build_t5_b weact_t5_b.conf

"$west_cmd" build -p always -b eps_stm32f405 "$small_node/app" \
    -d "$small_node/app/build_eps_node" -- \
    -DOVERLAY_CONFIG="$small_node/app/eps_node.conf;$small_node/renode/tests/eps_console.conf" \
    -DDTC_OVERLAY_FILE="$small_node/renode/tests/eps_console.overlay" \
    -DPython3_EXECUTABLE="$python_cmd"
