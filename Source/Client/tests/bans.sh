#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Two rules of the client's design that a compiler does not check:
#
#   - no writable variable outside an object: the state lives in the two roots
#     (app(), client()) and in the objects they hold. Read with nm from the
#     compiled objects: globals and statics, a function's own too.
#   - nothing draws but the *_view.cpp files, frame_view.cpp's draw list and
#     src/gfx/: elsewhere only the calls about the screen itself are allowed
#     (its size, showing the frame, ...: the first group in gfx/render.h).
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

screen='init|init_failure_text|deinit|resize|width|height|isvisible|flip|smooth|savescreen|cycle_gamma'
if grep -nE 'renderer->[a-z_]+' $(ls src/*/*.cpp | grep -vE '^src/gfx/|_view\.cpp$') | grep -vE "renderer->($screen)\b"; then
	echo "bans: only the *_view.cpp files draw (above: what draws elsewhere)"
	fail=1
fi
[ $fail -eq 0 ] && echo "bans: OK" || exit 1
