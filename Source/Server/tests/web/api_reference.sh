#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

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
