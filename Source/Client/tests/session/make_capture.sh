#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Re-creates tests/session/capture.bin: what the server sends to a scripted
# player in a short session (session.sim), from the server's fresh world.
# Only needed when a change of the protocol makes the old one unreadable:
# test_session.cpp takes it in, and make fuzz starts from its ticks.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SERVER=$(cd "$HERE/../../../Server" && pwd)

make -s -C "$SERVER" merc-server seed
dir=$(mktemp -d "${TMPDIR:-/tmp}/capture.XXXXXX")
trap 'rm -rf "$dir"' EXIT
cp "$SERVER/.obj/seed/world.db" "$SERVER/data/badnames.txt" "$SERVER/data/badwords.txt" "$dir/"
(cd "$dir" && "$SERVER/merc-server" simulate --ticks 450 --seed 1 \
	--script "$HERE/session.sim" --capture "$dir/capture.bin" > "$dir/sim.log" 2>&1) || {
	echo "make_capture: simulation failed:" >&2; tail -20 "$dir/sim.log" >&2; exit 1; }
cp "$dir/capture.bin" "$HERE/capture.bin"
echo "make_capture: wrote $HERE/capture.bin ($(wc -c < "$HERE/capture.bin") bytes)"
