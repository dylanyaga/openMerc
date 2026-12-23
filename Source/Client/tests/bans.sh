#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# A rule of the client's design that a compiler does not check (what can be found in the text is in bans.toml):
#
#   - no writable variable outside an object: the state lives in the two roots
#     (app(), client()) and in the objects they hold. Read with nm from the
#     compiled objects: globals and statics, a function's own too.
#
#   tests/bans.sh [BUILD]     (make check-bans; BUILD defaults to build/obj/linux)
set -euo pipefail
cd "$(dirname "$0")/.."
build=${1:-build/obj/linux}
fail=0

for src in src/*/*.cpp; do
	o=$build/${src#src/}
	o=${o%.cpp}.o
	[ -f "$o" ] || continue # the other system's
	# constant tables that hold addresses (.data.rel.ro) and the two roots are fine
	found=$(nm -C -f sysv "$o" | awk -F'|' '
		{ n = $1; c = $3; sec = $7; gsub(/ /, "", c); gsub(/ /, "", sec); sub(/ +$/, "", n) }
		sec ~ /rel\.ro/ { next }
		c ~ /^[BDbd]$/ && n !~ /^(the_app|the_client)$/ && n !~ /^(\.|guard variable)/ { print n }')
	if [ -n "$found" ]; then
		echo "bans: $src has a variable outside an object: $(echo "$found" | paste -sd, | sed 's/,/, /g')"
		fail=1
	fi
done
[ -n "$(ls "$build"/app/*.o 2>/dev/null)" ] || { echo "bans: no objects in $build (build first)" >&2; exit 1; }

[ $fail -eq 0 ] && echo "bans: OK (no variable outside an object)" || exit 1
