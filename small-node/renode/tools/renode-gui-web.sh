#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0

set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
SMALL_NODE=$(cd -- "$SCRIPT_DIR/../.." && pwd)
REPO_ROOT=$(cd -- "$SMALL_NODE/.." && pwd)
GUI_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/bac-renode-gui"
PACKAGE_ROOT="$GUI_ROOT/root"
RUNTIME_BASE="${XDG_RUNTIME_DIR:-/tmp}"
RUNTIME_DIR="$RUNTIME_BASE/bac-renode-gui"
DISPLAY_NUMBER=98
DISPLAY_VALUE=":$DISPLAY_NUMBER"
VNC_PORT=5900
WEB_PORT=6080
AUTH_FILE="$RUNTIME_DIR/Xauthority"
LIB_DIR="$PACKAGE_ROOT/usr/lib/x86_64-linux-gnu"
XORG_MODULES="$PACKAGE_ROOT/usr/lib/xorg/modules,/usr/lib/xorg/modules"
NOVNC_ROOT="$PACKAGE_ROOT/usr/share/novnc"
DEFAULT_RESC="renode/scripts/dual-node.resc"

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

wait_for_display() {
    local attempt
    for attempt in {1..50}; do
        if DISPLAY="$DISPLAY_VALUE" XAUTHORITY="$AUTH_FILE" xdpyinfo >/dev/null 2>&1; then
            return 0
        fi
        sleep 0.2
    done
    return 1
}

wait_for_port() {
    local port=$1
    local attempt
    for attempt in {1..50}; do
        if timeout 1 bash -c "</dev/tcp/127.0.0.1/$port" 2>/dev/null; then
            return 0
        fi
        sleep 0.2
    done
    return 1
}

stop_process() {
    local name=$1
    local pid
    pid=$(read_pid "$name" || true)
    if [[ -z "$pid" ]]; then
        return
    fi

    # start_process uses setsid, so PID is also the process-group ID.  A
    # launcher may exit before one of its child processes; stop the complete
    # group and wait on the group rather than only on its leader.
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

require_setup() {
    if [[ ! -x "$PACKAGE_ROOT/usr/bin/x11vnc" || ! -d "$NOVNC_ROOT" || ! -x "$REPO_ROOT/.venv/bin/websockify" ]]; then
        "$SCRIPT_DIR/setup-gui-web.sh"
    fi
}

start_desktop() {
    require_setup

    if ! is_running xorg; then
        if DISPLAY="$DISPLAY_VALUE" xdpyinfo >/dev/null 2>&1; then
            echo "Display $DISPLAY_VALUE is already owned by another X server." >&2
            echo "Stop it or choose another display before starting the managed GUI." >&2
            exit 1
        fi

        rm -f -- "$AUTH_FILE"
        touch "$AUTH_FILE"
        chmod 600 "$AUTH_FILE"
        xauth -f "$AUTH_FILE" add "$DISPLAY_VALUE" . "$(mcookie)"

        start_process xorg /usr/lib/xorg/Xorg "$DISPLAY_VALUE" \
            -config "$SCRIPT_DIR/xorg-dummy.conf" \
            -modulepath "$XORG_MODULES" \
            -auth "$AUTH_FILE" \
            -noreset -nolisten tcp \
            -logfile "$RUNTIME_DIR/Xorg.log"

        if ! wait_for_display; then
            echo "Virtual X server failed to start; see $RUNTIME_DIR/xorg.log" >&2
            exit 1
        fi
    fi

    DISPLAY="$DISPLAY_VALUE" XAUTHORITY="$AUTH_FILE" \
        xrandr --setmonitor RENODE 1600/423x1000/264+0+0 DUMMY0 >/dev/null 2>&1 || true

    if ! is_running openbox; then
        start_process openbox env \
            DISPLAY="$DISPLAY_VALUE" \
            XAUTHORITY="$AUTH_FILE" \
            LD_LIBRARY_PATH="$LIB_DIR" \
            XDG_DATA_DIRS="$PACKAGE_ROOT/usr/share:/usr/local/share:/usr/share" \
            "$PACKAGE_ROOT/usr/bin/openbox"
    fi

    if ! is_running x11vnc; then
        start_process x11vnc env \
            DISPLAY="$DISPLAY_VALUE" \
            XAUTHORITY="$AUTH_FILE" \
            LD_LIBRARY_PATH="$LIB_DIR" \
            "$PACKAGE_ROOT/usr/bin/x11vnc" \
            -display "$DISPLAY_VALUE" -auth "$AUTH_FILE" \
            -localhost -rfbport "$VNC_PORT" -forever -shared -nopw -noxdamage
        if ! wait_for_port "$VNC_PORT"; then
            echo "VNC server failed to start; see $RUNTIME_DIR/x11vnc.log" >&2
            exit 1
        fi
    fi

    if ! is_running websockify; then
        start_process websockify \
            "$REPO_ROOT/.venv/bin/websockify" \
            --web "$NOVNC_ROOT" --file-only \
            "127.0.0.1:$WEB_PORT" "127.0.0.1:$VNC_PORT"
        if ! wait_for_port "$WEB_PORT"; then
            echo "noVNC gateway failed to start; see $RUNTIME_DIR/websockify.log" >&2
            exit 1
        fi
    fi
}

start_renode() {
    local resc=${1:-$DEFAULT_RESC}
    if is_running renode; then
        echo "Renode is already running (PID $(read_pid renode))."
        return
    fi

    (
        cd "$SMALL_NODE"
        start_process renode env \
            DISPLAY="$DISPLAY_VALUE" \
            XAUTHORITY="$AUTH_FILE" \
            GDK_BACKEND=x11 \
            "$HOME/.local/bin/renode" "$resc" -e start
    )
}

print_status() {
    local name
    for name in xorg openbox x11vnc websockify renode; do
        if is_running "$name"; then
            printf '%-10s running (PID %s)\n' "$name" "$(read_pid "$name")"
        else
            printf '%-10s stopped\n' "$name"
        fi
    done
    echo
    echo "Remote URL: http://127.0.0.1:$WEB_PORT/vnc.html?autoconnect=1&resize=scale"
    echo "Display:    $DISPLAY_VALUE"
    echo "Logs:       $RUNTIME_DIR"
}

command_name=${1:-start}
shift || true

case "$command_name" in
    start)
        start_desktop
        start_renode "${1:-$DEFAULT_RESC}"
        print_status
        ;;
    desktop)
        start_desktop
        print_status
        ;;
    status)
        print_status
        ;;
    screenshot)
        output_path=${1:-/tmp/renode-gui.png}
        DISPLAY="$DISPLAY_VALUE" XAUTHORITY="$AUTH_FILE" import -window root "$output_path"
        echo "Saved $output_path"
        ;;
    logs)
        echo "$RUNTIME_DIR"
        ;;
    stop)
        stop_process renode
        stop_process websockify
        stop_process x11vnc
        stop_process openbox
        stop_process xorg
        echo "Renode web GUI stopped."
        ;;
    restart)
        "$0" stop
        "$0" start "${1:-$DEFAULT_RESC}"
        ;;
    *)
        echo "Usage: $0 {start [resc]|desktop|status|screenshot [png]|logs|stop|restart [resc]}" >&2
        exit 2
        ;;
esac
