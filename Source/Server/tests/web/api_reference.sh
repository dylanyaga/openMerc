#!/bin/bash
# The public web API against its recorded answers (api_reference.py), on a
# copy of the repo's world.
#
#   tests/web/api_reference.sh [merc-server] [--record]
set -euo pipefail
cd "$(dirname "$0")/../.."
SERVER=$(realpath "${1:-./merc-server}")
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-api.XXXXXX")
trap 'rm -rf "$RUN"' EXIT
mkdir -p "$RUN/.dat"
cp --reflink=auto .dat/*.dat "$RUN/.dat/"
python3 -I tests/web/api_reference.py "$SERVER" "$RUN" "${@:2}"
