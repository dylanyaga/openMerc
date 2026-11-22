#!/bin/bash
# The web API (merc-server api) against info.cgi, on a copy of the repo's
# world: see api_parity.py.
#
#   tests/web/api_parity.sh [merc-server] [info.cgi]
set -euo pipefail
cd "$(dirname "$0")/../.."
SERVER=$(realpath "${1:-./merc-server}")
INFO=$(realpath "${2:-./info.cgi}")
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-api.XXXXXX")
trap 'rm -rf "$RUN"' EXIT
mkdir -p "$RUN/.dat"
cp --reflink=auto .dat/*.dat "$RUN/.dat/"
python3 -I tests/web/api_parity.py "$SERVER" "$INFO" "$RUN"
