#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
REPO_DIR=$(cd -- "$SCRIPT_DIR/../.." && pwd)
ELF="$REPO_DIR/medium-node/.workspace/fprime-zephyr-reference/build-fprime-automatic-zephyr/zephyr/zephyr.elf"
GUI_MANAGER="$REPO_DIR/small-node/renode/tools/renode-gui-web.sh"
GUI_RUNTIME="${XDG_RUNTIME_DIR:-/tmp}/bac-renode-gui"
RESC="medium-node/renode/scripts/medium-node-gds.resc"

if [[ ! -f "$ELF" ]]; then
    "$SCRIPT_DIR/build.sh"
fi

if command -v renode >/dev/null 2>&1; then
    RENODE=$(command -v renode)
elif [[ -x "$HOME/.local/bin/renode" ]]; then
    RENODE="$HOME/.local/bin/renode"
else
    echo "Renode was not found in PATH or at $HOME/.local/bin/renode." >&2
    exit 1
fi

# A VS Code Remote SSH terminal normally has no usable X display.  Reuse the
# repository's virtual X11/noVNC desktop in that case, while preserving a real
# local/X11-forwarded display when one is available.
if [[ -z "${DISPLAY:-}" ]] || ! xdpyinfo >/dev/null 2>&1; then
    "$GUI_MANAGER" desktop
    export DISPLAY=:98
    export XAUTHORITY="$GUI_RUNTIME/Xauthority"
    export GDK_BACKEND=x11
    echo
    echo "Open the Renode GUI through VS Code's forwarded port 6080:"
    echo "  http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale"
    echo
fi

cd "$REPO_DIR"
exec "$RENODE" "$RESC"
