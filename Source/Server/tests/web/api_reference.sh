#!/bin/bash
# The public web API against its recorded answers (api_reference.py), on a
# copy of the test world (.obj/testworld, make testworld).
#
#   tests/web/api_reference.sh [merc-server] [--record]
set -euo pipefail
cd "$(dirname "$0")/../.."
SERVER=$(realpath "${1:-./merc-server}")
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-api.XXXXXX")
trap 'rm -rf "$RUN"' EXIT
[ -f .obj/testworld/world.db ] || { echo "no test world: make testworld" >&2; exit 1; }
cp --reflink=auto .obj/testworld/world.db "$RUN/"
python3 -I tests/web/api_reference.py "$SERVER" "$RUN" "${@:2}"
