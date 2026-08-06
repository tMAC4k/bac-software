#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
SMALL_NODE=$(cd -- "$SCRIPT_DIR/../.." && pwd)
REPO_ROOT=$(cd -- "$SMALL_NODE/.." && pwd)
GUI_MANAGER="$SCRIPT_DIR/renode-gui-web.sh"
VCAN_IFACE=${VCAN_IFACE:-vcan0}
GUI_VARIANT=${BAC_GUI_VARIANT:-eps}
RUNTIME_BASE="${XDG_RUNTIME_DIR:-/tmp}"
RUNTIME_DIR="$RUNTIME_BASE/bac-sbc-eps-gui"
GDS_PORT=5000
FSW_PORT=50000
GDS="$REPO_ROOT/large-node/fprime/fprime-venv/bin/fprime-gds"
DICTIONARY="$REPO_ROOT/large-node/fprime/build-artifacts/Linux/BacSbc/dict/BacSbcTopologyDictionary.json"
SBC="$REPO_ROOT/large-node/fprime/build-fprime-linux-csp/bin/Linux/BacSbc"
EPS_ELF="$SMALL_NODE/app/build_eps_renode/zephyr/zephyr.elf"
MCU1_ELF="$SMALL_NODE/app/build_mcu1_renode/zephyr/zephyr.elf"
MCU2_ELF="$SMALL_NODE/app/build_mcu2_renode/zephyr/zephyr.elf"

case "$GUI_VARIANT" in
    eps)
        RENODE_RESC="renode/scripts/eps-fprime-socketcan-gui.resc"
        STACK_LABEL="SBC/EPS"
        CONSOLE_LABEL="EPS console"
        REQUIRED_FIRMWARE=("$EPS_ELF")
        ;;
    four-node)
        RENODE_RESC="renode/scripts/four-node-fprime-socketcan-gui.resc"
        STACK_LABEL="SBC/four-node"
        CONSOLE_LABEL="MCU consoles"
        REQUIRED_FIRMWARE=("$MCU1_ELF" "$MCU2_ELF" "$EPS_ELF")
        ;;
    *)
        echo "Unknown BAC_GUI_VARIANT: $GUI_VARIANT" >&2
        exit 2
        ;;
esac

mkdir -p "$RUNTIME_DIR"

pid_file() {
    printf '%s/%s.pid\n' "$RUNTIME_DIR" "$1"
}

read_pid() {
    local file
    file=$(pid_file "$1")
    [[ -f "$file" ]] && tr -d '[:space:]' < "$file"
}

is_running() {
    local pid
    pid=$(read_pid "$1" || true)
    [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null
}

start_process() {
    local name=$1
    shift
    setsid "$@" >"$RUNTIME_DIR/$name.log" 2>&1 < /dev/null &
    printf '%s\n' "$!" > "$(pid_file "$name")"
}

stop_process() {
    local name=$1
    local pid
    pid=$(read_pid "$name" || true)
    if [[ -z "$pid" ]]; then
        return
    fi

    # start_process uses setsid, so PID is also the process-group ID.  Wait on
    # the whole group: fprime-gds can exit before its communication workers,
    # leaving those workers connected to the shared ZeroMQ endpoints.
    if kill -0 -- "-$pid" 2>/dev/null; then
        kill -TERM -- "-$pid" 2>/dev/null || true
        for _ in {1..25}; do
            kill -0 -- "-$pid" 2>/dev/null || break
            sleep 0.2
        done
        kill -KILL -- "-$pid" 2>/dev/null || true
    elif kill -0 "$pid" 2>/dev/null; then
        kill "$pid" 2>/dev/null || true
    fi
    rm -f -- "$(pid_file "$name")"
}

wait_for_port() {
    local port=$1
    local attempt
    for attempt in {1..100}; do
        if timeout 1 bash -c "</dev/tcp/127.0.0.1/$port" 2>/dev/null; then
            return 0
        fi
        sleep 0.2
    done
    return 1
}

require_artifacts() {
    local artifact
    for artifact in "$GDS" "$DICTIONARY" "$SBC" "${REQUIRED_FIRMWARE[@]}"; do
        if [[ ! -e "$artifact" ]]; then
            echo "Missing required artifact: $artifact" >&2
            exit 1
        fi
    done

    if ! ip link show "$VCAN_IFACE" >/dev/null 2>&1; then
        echo "SocketCAN interface $VCAN_IFACE does not exist." >&2
        echo "Run the VS Code task 'SBC EPS GUI: Setup vcan0 (sudo)' once after boot," >&2
        echo "or run: sudo $SCRIPT_DIR/setup-vcan.sh $VCAN_IFACE" >&2
        exit 1
    fi

    if [[ $(cat "/sys/class/net/$VCAN_IFACE/operstate") != "unknown" &&
          $(cat "/sys/class/net/$VCAN_IFACE/operstate") != "up" ]]; then
        echo "SocketCAN interface $VCAN_IFACE is not up." >&2
        exit 1
    fi
}

start_stack() {
    require_artifacts

    stop_process sbc
    stop_process gds
    "$GUI_MANAGER" stop >/dev/null
    "$GUI_MANAGER" desktop >/dev/null

    start_process gds "$GDS" \
        --no-app \
        --gui-addr 127.0.0.1 \
        --gui-port "$GDS_PORT" \
        --dictionary "$DICTIONARY" \
        --communication-selection ip \
        --ip-address 127.0.0.1 \
        --ip-port "$FSW_PORT"

    if ! wait_for_port "$GDS_PORT" || ! wait_for_port "$FSW_PORT"; then
        echo "F Prime GDS failed to start; see $RUNTIME_DIR/gds.log" >&2
        exit 1
    fi

    start_process sbc "$SBC" -a 127.0.0.1 -p "$FSW_PORT" -c "$VCAN_IFACE"
    sleep 1
    if ! is_running sbc; then
        echo "BacSbc exited during startup; see $RUNTIME_DIR/sbc.log" >&2
        exit 1
    fi

    "$GUI_MANAGER" start "$RENODE_RESC" >/dev/null
}

print_status() {
    local name
    printf 'vcan      %s\n' "$(ip link show "$VCAN_IFACE" >/dev/null 2>&1 && echo 'ready' || echo 'missing')"
    for name in gds sbc; do
        if is_running "$name"; then
            printf '%-10s running (PID %s)\n' "$name" "$(read_pid "$name")"
        else
            printf '%-10s stopped\n' "$name"
        fi
    done
    "$GUI_MANAGER" status
    echo
    echo "F Prime GDS: http://127.0.0.1:$GDS_PORT"
    printf '%-12s %s\n' "$CONSOLE_LABEL:" "http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale"
    echo "Logs:        $RUNTIME_DIR"
}

command_name=${1:-start}

case "$command_name" in
    start)
        start_stack
        print_status
        ;;
    status)
        print_status
        ;;
    stop)
        "$GUI_MANAGER" stop >/dev/null
        stop_process sbc
        stop_process gds
        echo "$STACK_LABEL GUI stack stopped."
        ;;
    restart)
        "$0" stop
        "$0" start
        ;;
    logs)
        echo "$RUNTIME_DIR"
        ;;
    *)
        echo "Usage: $0 {start|status|stop|restart|logs}" >&2
        exit 2
        ;;
esac
