#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Regenerates tests/golden/golden2.sim (tests/golden/make_golden2.py): a first
# script without NPC numbers is run for PROBE_TICKS ticks (only the logins
# happen by then, the NPCs have appeared), and the world it leaves gives the
# numbers for the real script. Afterwards: tests/golden/golden.sh --record --only golden2.
set -euo pipefail
cd "$(dirname "$0")/../.."
PROBE_TICKS=400

make -s golden-bin seed >/dev/null
dir=$(mktemp -d "${TMPDIR:-/tmp}/golden2.XXXXXX")
trap 'rm -rf "$dir"' EXIT
python3 -I tests/golden/make_golden2.py .obj/seed/world.db > "$dir/first.sim"
cp .obj/seed/world.db data/badnames.txt data/badwords.txt "$dir/"
cp tests/golden/golden2.conf "$dir/server.conf"
(cd "$dir" && "$OLDPWD/.obj/golden/merc-server" simulate --ticks $PROBE_TICKS --seed 1 --script first.sim \
	> sim.log 2>&1) || { echo "make_golden2: probe run failed:" >&2; tail "$dir/sim.log" >&2; exit 1; }
python3 -I tests/golden/make_golden2.py .obj/seed/world.db "$dir/world.db" > tests/golden/golden2.sim
echo "make_golden2: wrote tests/golden/golden2.sim ($(grep -vc '^#' tests/golden/golden2.sim) commands)"
