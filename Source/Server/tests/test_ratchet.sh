#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The ratchet for the tests' independence from content/: counts, per test
# file, what ties a test to the shipped world, and fails if a count went up
# compared with tests/test_ratchet.txt. It also fails when a count went down
# but the file wasn't updated (--update), so the numbers are locked in as
# they fall. The goal is zero everywhere except the content tests
# (tests/fixture.h says how a test builds its own world).
#
#   tests/test_ratchet.sh            compare (make check)
#   tests/test_ratchet.sh --update   write the current counts
#   tests/test_ratchet.sh --summary  the totals per kind
#
# Kinds:
#   digest   a hash of what happened, compared with a pinned 64-bit number: any
#            field or content change moves it, and it does not say what is wrong
#   world    the shipped test world: OpenWorld, copy_world (use BlankWorld)
#   player   a scripted player of that world by name or slot: Dorun, Tomtane, 1352, litan
#   pick     a subject taken out of the world: chars_where, items_in_world, first_npc, items_with

set -euo pipefail
cd "$(dirname "$0")/.."

FILE=tests/test_ratchet.txt
HEADER="# tests/test_ratchet.sh --update: per test file, what ties it to the shipped world (only goes down)"

count() {   # kind regex file
	grep -cE "$2" "$3" || true
}

current() {
	echo "$HEADER"
	for f in tests/test_*.cpp; do
		for kind in digest world player pick; do
			case $kind in
			digest) re='\bDigest\b|\.h == *(0x[0-9a-fA-F]{12,}|[0-9]{15,})[uU][lL][lL]' ;;
			world) re='\b(OpenWorld|copy_world)\b' ;;
			player) re='\b(Dorun|Tomtane|1352|litan)\b' ;;
			pick) re='\b(chars_where|items_in_world|first_npc|items_with)\b' ;;
			esac
			n=$(count "$kind" "$re" "$f")
			[ "$n" -gt 0 ] && echo "$f $kind $n"
		done
	done
	return 0
}

case "${1:-}" in
--update)
	current > $FILE
	echo "test ratchet: $FILE written"
	;;
--summary)
	current | grep -v '^#' | awk '{t[$2]+=$3} END {for (k in t) print k, t[k]}' | sort
	;;
*)
	tmp=$(mktemp)
	trap 'rm -f "$tmp"' EXIT
	current > "$tmp"
	if diff -q "$FILE" "$tmp" >/dev/null; then
		exit 0
	fi
	status=0
	while read -r f kind n; do
		old=$(awk -v f="$f" -v k="$kind" '$1 == f && $2 == k {print $3}' $FILE)
		old=${old:-0}
		if [ "$n" -gt "$old" ]; then
			echo "test ratchet: $f $kind rose from $old to $n: build the test's world with fixture.h"
			status=1
		fi
	done < <(grep -v '^#' "$tmp")
	if [ $status = 0 ]; then
		echo "test ratchet: counts fell: run tests/test_ratchet.sh --update"
		status=1
	fi
	exit $status
	;;
esac
