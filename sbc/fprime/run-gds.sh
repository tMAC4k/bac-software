#!/bin/sh
# run-gds.sh : launch the F Prime Ground Data System (GDS) for the CM5 SBC.
#
# Serves:
#   - the IP comm on 0.0.0.0:50000  (the on-target bac-sbc connects in to this)
#   - the web GUI  on 0.0.0.0:5000  (telemetry, events, and commanding)
#
# Run this on the GDS host, then open  http://<gds-host>:5000  in a browser.
# The CM5's bac-sbc.service connects out to <gds-host>:50000 automatically.
#
# Commanding (uplink): use the GUI Commanding tab, or the REST API. Commands
# must go through THIS running GDS (it holds the TCP link to the FSW); a
# separate `fprime-cli` process spins up its own pipeline and does NOT reach the
# FSW. Example, no-arg NO_OP (the protection key must be 0xfeedcafe):
#
#   curl -X PUT http://127.0.0.1:5000/commands/CdhCore.cmdDisp.CMD_NO_OP \
#        -H 'Content-Type: application/json' \
#        -d '{"key":"0xfeedcafe","arguments":[]}'
#
# The FSW replies with OpCodeDispatched / NoOpReceived / OpCodeCompleted events
# (visible in the GUI Events tab and in logs/<timestamp>/event.log).
set -e
HERE=$(CDPATH= cd "$(dirname "$0")" && pwd)
. "$HERE/fprime-venv/bin/activate"
DICT="$HERE/build-artifacts/aarch64-linux/BacSbc/dict/BacSbcTopologyDictionary.json"
# Launch from the deployment directory so fprime-gds picks up its
# BacSbc/fprime-gds.yml (no-app, gui-addr). The remaining options are
# fprime-gds defaults; only the build-specific dictionary stays explicit.
cd "$HERE/BacSbc"
echo "GDS GUI:  http://0.0.0.0:5000   (open from the LAN)"
echo "FSW comm: 0.0.0.0:50000         (bac-sbc connects here)"
exec fprime-gds --dictionary "$DICT"
