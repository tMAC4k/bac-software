#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
MEDIUM_DIR=$(cd -- "$SCRIPT_DIR/.." && pwd)
REPO_DIR=$(cd -- "$MEDIUM_DIR/.." && pwd)
REFERENCE_DIR="$MEDIUM_DIR/.workspace/fprime-zephyr-reference"
ELF="$REFERENCE_DIR/build-fprime-automatic-zephyr/zephyr/zephyr.elf"
DICTIONARY="$REFERENCE_DIR/build-fprime-automatic-zephyr/FprimeZephyrReference/ReferenceDeployment/Top/ReferenceDeploymentTopologyDictionary.json"
GUI_MANAGER="$REPO_DIR/small-node/renode/tools/renode-gui-web.sh"
GUI_RUNTIME="${XDG_RUNTIME_DIR:-/tmp}/bac-renode-gui"
RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp}/bac-medium-gds"
LOG_ROOT="$RUNTIME_DIR/fprime-logs"
ACTIVE_LOG_FILE="$RUNTIME_DIR/active-log-dir"
UART_LINK=/tmp/bac-medium-uart
GDS_PORT=${BAC_MEDIUM_GDS_PORT:-5000}
RESC="medium-node/renode/scripts/medium-node-gds.resc"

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

    if kill -0 -- "-$pid" 2>/dev/null; then
        kill -TERM -- "-$pid" 2>/dev/null || true
        for _ in {1..30}; do
            kill -0 -- "-$pid" 2>/dev/null || break
            sleep 0.2
        done
        kill -KILL -- "-$pid" 2>/dev/null || true
    elif kill -0 "$pid" 2>/dev/null; then
        kill "$pid" 2>/dev/null || true
    fi
    rm -f -- "$(pid_file "$name")"
}

wait_for_uart() {
    for _ in {1..100}; do
        if [[ -L "$UART_LINK" && -e "$UART_LINK" ]]; then
            return 0
        fi
        if ! is_running renode; then
            return 1
        fi
        sleep 0.1
    done
    return 1
}

wait_for_port() {
    local port=$1
    for _ in {1..150}; do
        if timeout 1 bash -c "</dev/tcp/127.0.0.1/$port" 2>/dev/null; then
            return 0
        fi
        if ! is_running gds; then
            return 1
        fi
        sleep 0.1
    done
    return 1
}

find_renode() {
    if command -v renode >/dev/null 2>&1; then
        command -v renode
    elif [[ -x "$HOME/.local/bin/renode" ]]; then
        printf '%s\n' "$HOME/.local/bin/renode"
    else
        return 1
    fi
}

print_status() {
    local name
    for name in renode gds; do
        if is_running "$name"; then
            printf '%-8s running (PID %s)\n' "$name" "$(read_pid "$name")"
        else
            printf '%-8s stopped\n' "$name"
        fi
    done
    if [[ -L "$UART_LINK" && -e "$UART_LINK" ]]; then
        printf '%-8s %s -> %s\n' uart "$UART_LINK" "$(readlink "$UART_LINK")"
    else
        printf '%-8s unavailable\n' uart
    fi
    echo
    echo "F Prime GDS: http://127.0.0.1:$GDS_PORT"
    echo "Renode GUI:  http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale"
    echo "Service logs: $RUNTIME_DIR"
    if [[ -f "$ACTIVE_LOG_FILE" ]]; then
        echo "F Prime logs: $(<"$ACTIVE_LOG_FILE")"
    fi
}

start_system() {
    local renode
    local run_log_dir

    if is_running renode || is_running gds; then
        echo "The medium-node simulation is already running."
        print_status
        return
    fi

    if [[ ! -f "$ELF" || ! -f "$DICTIONARY" ]]; then
        "$SCRIPT_DIR/build.sh"
    fi

    renode=$(find_renode || true)
    if [[ -z "$renode" ]]; then
        echo "Renode was not found in PATH or at $HOME/.local/bin/renode." >&2
        exit 1
    fi
    if [[ ! -x "$REFERENCE_DIR/fprime-venv/bin/fprime-gds" ]]; then
        echo "F Prime GDS is missing; run medium-node/tools/setup.sh first." >&2
        exit 1
    fi
    if timeout 1 bash -c "</dev/tcp/127.0.0.1/$GDS_PORT" 2>/dev/null; then
        echo "Port $GDS_PORT is already in use. Stop the other GDS or set BAC_MEDIUM_GDS_PORT." >&2
        exit 1
    fi

    "$GUI_MANAGER" desktop >/dev/null

    start_process renode env \
        DISPLAY=:98 \
        XAUTHORITY="$GUI_RUNTIME/Xauthority" \
        GDK_BACKEND=x11 \
        "$renode" "$RESC" -e start

    if ! wait_for_uart; then
        echo "Renode did not create $UART_LINK; see $RUNTIME_DIR/renode.log" >&2
        stop_process renode
        exit 1
    fi

    mkdir -p "$LOG_ROOT"
    run_log_dir="$LOG_ROOT/$(date +%Y%m%d-%H%M%S)-$$"
    printf '%s\n' "$run_log_dir" > "$ACTIVE_LOG_FILE"
    start_process gds \
        "$REFERENCE_DIR/fprime-venv/bin/fprime-gds" \
        -n \
        --dictionary "$DICTIONARY" \
        --communication-selection uart \
        --uart-device "$UART_LINK" \
        --uart-baud 115200 \
        --uart-skip-port-check \
        --framing-selection space-packet-space-data-link \
        --output-unframed-data uart-console.log \
        --gui html \
        --gui-addr 127.0.0.1 \
        --gui-port "$GDS_PORT" \
        --logs "$run_log_dir" \
        --log-directly \
        --log-to-stdout

    if ! wait_for_port "$GDS_PORT"; then
        echo "F Prime GDS did not open port $GDS_PORT; see $RUNTIME_DIR/gds.log" >&2
        stop_process gds
        stop_process renode
        exit 1
    fi

    print_status
}

stop_system() {
    stop_process gds
    stop_process renode
    if [[ -L "$UART_LINK" ]]; then
        rm -f -- "$UART_LINK"
    fi
    echo "Medium-node Renode and F Prime GDS stopped."
}

command_name=${1:-start}
case "$command_name" in
    start)
        start_system
        ;;
    status)
        print_status
        ;;
    logs)
        echo "Service logs: $RUNTIME_DIR"
        if [[ -f "$ACTIVE_LOG_FILE" ]]; then
            echo "F Prime logs: $(<"$ACTIVE_LOG_FILE")"
        fi
        ;;
    stop)
        stop_system
        ;;
    restart)
        stop_system
        start_system
        ;;
    *)
        echo "Usage: $0 {start|status|logs|stop|restart}" >&2
        exit 2
        ;;
esac
