#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Opens every workspace (and the view options) in one program and takes its picture, for make test-deep: the screen
# code is not in the unit tests. Needs a display; windows appear for a moment. usage: tests/screens.sh PROGRAM OUT_DIR
set -u
program=$1 out=$2
if [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
	echo "test-deep: no display, so the screens were skipped"
	exit 0
fi
mkdir -p "$out"
status=0
n=0
shot()
{
	n=$((n + 1))
	if ! "$program" "$@" --screenshot "$out/$n.png" > "$out/$n.log" 2>&1; then
		echo "test-deep: screens failed: $* ($out/$n.log)" >&2
		grep -m1 -E "ERROR|runtime error" "$out/$n.log" >&2
		status=1
	fi
}
for w in terrain move flags zones areas items pentagrams portals spawners loot poles shrines npcs quests dialogue recipes art players; do
	shot --workspace "$w"
done
shot --workspace flags --flags 0xffffffff --areas --grid
shot --workspace terrain --hide-walls --light --transparent --zoom 3
shot --workspace terrain --zoom 0.1
shot --workspace zones --zones --zone 1 --tool rect
shot --workspace areas --area 0
shot --workspace items --tool item
[ $status = 0 ] && echo "test-deep: screens: $n pictures, no error"
exit $status
