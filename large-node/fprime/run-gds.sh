#!/bin/sh
# run-gds.sh : launch the F Prime Ground Data System (GDS) for the CM5 SBC.
#
# The served ports, usage, and commanding (uplink) notes live in
# large-node/fprime/README.md (Ground Data System section).
set -e
HERE=$(CDPATH= cd "$(dirname "$0")" && pwd)
. "$HERE/fprime-venv/bin/activate"
# Launch from the deployment directory so fprime-gds picks up BacSbc/fprime-gds.yml
# (no-app, gui-addr, dictionary). fprime-gds prints the bound addresses on start.
cd "$HERE/BacSbc"
exec fprime-gds
