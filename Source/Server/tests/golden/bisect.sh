#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Finds the first tick at which two server builds differ in a golden scenario,
# and which world tables (or the output to the players) differ there.
#
#   tests/golden/bisect.sh [--only golden|golden2] [--every N] OLD [NEW]
#
# OLD and NEW are merc-server binaries or git commits (a commit is built as the
# golden variant in a temporary worktree; it must know simulate --hashes).
# NEW defaults to the current golden build (.obj/golden/merc-server).
#
# Both run the scenario with --hashes every N ticks (default 100); then both
# run again up to the first differing line, hashing every tick.

set -euo pipefail
cd "$(dirname "$0")/../.."

SC=golden
EVERY=100
SEED=${GOLDEN_SEED:-1}
ARGS=()
while [ $# -gt 0 ]; do
	case "$1" in
		--only)  SC=$2; shift ;;
		--every) EVERY=$2; shift ;;
		-*) echo "usage: $0 [--only golden|golden2] [--every N] OLD [NEW]" >&2; exit 2 ;;
		*) ARGS+=("$1") ;;
	esac
	shift
done
[ ${#ARGS[@]} -ge 1 ] && [ ${#ARGS[@]} -le 2 ] || { echo "usage: $0 [--only golden|golden2] [--every N] OLD [NEW]" >&2; exit 2; }

WORK=$(mktemp -d "${TMPDIR:-/tmp}/bisect.XXXXXX")
trap 'git worktree remove --force "$WORK/tree" >/dev/null 2>&1 || true; rm -rf "$WORK"' EXIT

# a binary for $1 (file or commit) -> prints its path
binary_for() {
	if [ -x "$1" ] && [ -f "$1" ]; then realpath "$1"; return; fi
	local rev
	rev=$(git rev-parse --verify --quiet "$1^{commit}") || { echo "bisect: $1 is neither a binary nor a commit" >&2; exit 2; }
	echo "bisect: building $1 (${rev:0:10}) in a worktree" >&2
	git worktree add --detach "$WORK/tree" "$rev" >/dev/null 2>&1
	mkdir -p "$WORK/tree/Source/Server/.obj"
	cp -r .obj/third_party "$WORK/tree/Source/Server/.obj/" 2>/dev/null || true
	make -s -C "$WORK/tree/Source/Server" golden-bin >"$WORK/build.log" 2>&1 || {
		echo "bisect: build of $1 failed:" >&2; tail -20 "$WORK/build.log" >&2; exit 1; }
	cp "$WORK/tree/Source/Server/.obj/golden/merc-server" "$WORK/merc-server-$rev"
	git worktree remove --force "$WORK/tree" >/dev/null 2>&1
	echo "$WORK/merc-server-$rev"
}

make -s golden-bin seed >/dev/null
OLD=$(binary_for "${ARGS[0]}")
NEW=$(binary_for "${ARGS[1]:-.obj/golden/merc-server}")

# run <binary> <ticks> <every> <out>
run() {
	local dir="$WORK/run.$RANDOM"
	mkdir -p "$dir"
	cp .obj/seed/world.db data/badnames.txt data/badwords.txt "$dir/"
	[ ! -f "tests/golden/$SC.conf" ] || cp "tests/golden/$SC.conf" "$dir/server.conf"
	(cd "$dir" && "$1" simulate --ticks "$2" --seed "$SEED" --script "$OLDPWD/tests/golden/$SC.sim" \
		--hashes "$4" --hash-every "$3" >sim.log 2>&1) || {
		echo "bisect: $1 failed (does it know --hashes?):" >&2; tail -5 "$dir/sim.log" >&2; exit 1; }
	rm -rf "$dir"
}

# the first differing "tick" line of two hash files ("" if none)
first_diff() {
	paste -d'\n' "$1" "$2" | awk 'NR % 2 { a = $0; next } a != $0 { print a; exit }' | awk '{print $2}'
}

# the fields that differ in that tick's lines
fields_differ() {
	local a b
	a=$(grep "^tick $3 " "$1" | tr ' ' '\n' | tail -n +3)
	b=$(grep "^tick $3 " "$2" | tr ' ' '\n' | tail -n +3)
	diff <(echo "$a") <(echo "$b") | sed -n 's/^< \([a-z]*\)=.*/\1/p' | tr '\n' ' '
}

# the ticks to run: GOLDEN_TICKS, else the script's "# golden-ticks N" line, else 10800
TICKS=${GOLDEN_TICKS:-$(sed -n 's/^# golden-ticks \([0-9]*\)$/\1/p' "tests/golden/$SC.sim" | grep . || echo 10800)}
echo "bisect: $SC, $TICKS ticks, hashes every $EVERY"
run "$OLD" "$TICKS" "$EVERY" "$WORK/old.txt"
run "$NEW" "$TICKS" "$EVERY" "$WORK/new.txt"
T=$(first_diff "$WORK/old.txt" "$WORK/new.txt")
if [ -z "$T" ]; then
	echo "bisect: no difference (every $EVERY ticks and at the end)"
	exit 0
fi
echo "bisect: first difference at or before tick $T; narrowing"
if [ "$T" -gt 0 ] && [ "$EVERY" -gt 1 ]; then
	run "$OLD" $((T + 1)) 1 "$WORK/old1.txt"
	run "$NEW" $((T + 1)) 1 "$WORK/new1.txt"
	T1=$(first_diff "$WORK/old1.txt" "$WORK/new1.txt")
	[ -n "$T1" ] && T=$T1 && cp "$WORK/old1.txt" "$WORK/old.txt" && cp "$WORK/new1.txt" "$WORK/new.txt"
fi
echo "bisect: the builds first differ after tick $T: $(fields_differ "$WORK/old.txt" "$WORK/new.txt" "$T")"
exit 1
