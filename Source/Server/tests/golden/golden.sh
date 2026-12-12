#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Golden-run test for the server refactoring (see tests/README.md): builds a deterministic variant of the current server, runs
# `merc-server simulate` on a throwaway copy of the fresh world (.obj/seed: make seed,
# content/ loaded and populated) with the scripted players in tests/golden/golden.sim,
# and compares SHA-256 hashes of the world at the end (simulate --world-out: every
# table in the original .dat layout) and of everything sent to the players against
# a recorded reference.
#
# Two scenarios, each with its own script and reference:
#   golden   tests/golden/golden.sim  -> reference.txt   (login, walk, talk, re-login)
#   golden2  tests/golden/golden2.sim -> reference2.txt  (fights, items, shops, depot,
#            spells, god commands; runs with tests/golden/golden2.conf as server.conf)
#
#   tests/golden/golden.sh            compare every scenario against its reference
#   tests/golden/golden.sh --record   (re)record the references from the current code
#   tests/golden/golden.sh --twice    also run twice and check the run is deterministic
#   tests/golden/golden.sh --only NAME   one scenario
#
# Each run also prints the simulated ticks per second (wall clock): a change
# that makes the game noticeably slower shows there.
# A failed comparison: tests/golden/bisect.sh finds the first tick that differs.
#
# Environment: GOLDEN_TICKS (default: the script's "# golden-ticks N" line, else
# 10800 = 10 game minutes), GOLDEN_SEED (1),
# KEEP_RUNDIR=1 keeps the run directory.
#
# The golden binary is built with -ftrivial-auto-var-init=zero: the legacy
# packets used to carry uninitialised stack bytes (fixed since: packet
# buffers are zeroed, and the normal build now sends the same bytes); the
# flag stays as a guard, so a leak brought back by later code shows up as
# nondeterminism here rather than as a changed reference. Production builds
# don't use it.
# The reference depends on content/ and on tests/golden/golden.sim (its re-login
# uses the keys the first character gets in this run): re-record after a
# deliberate change to either, or to behaviour.

set -euo pipefail
cd "$(dirname "$0")/../.."

SEED=${GOLDEN_SEED:-1}
GOLDEN_OBJ=.obj/golden
BIN=${GOLDEN_BIN:-$GOLDEN_OBJ/merc-server} # GOLDEN_BIN: another build (make san-bin, pattern-bin), not rebuilt here
MODE=compare
TWICE=0
ONLY=
SCENARIOS="golden golden2"
while [ $# -gt 0 ]; do
	case "$1" in
		--record) MODE=record ;;
		--twice)  TWICE=1 ;;
		--only)   ONLY=$2; shift ;;
		*) echo "usage: $0 [--record] [--twice] [--only golden|golden2]" >&2; exit 2 ;;
	esac
	shift
done
if [ -n "$ONLY" ]; then
	case " $SCENARIOS " in *" $ONLY "*) SCENARIOS=$ONLY ;; *) echo "golden: no scenario $ONLY" >&2; exit 2 ;; esac
fi

script_of() { echo "tests/golden/$1.sim"; }
ref_of()    { [ "$1" = golden ] && echo tests/golden/reference.txt || echo "tests/golden/reference${1#golden}.txt"; }
conf_of()   { echo "tests/golden/$1.conf"; }   # used if it exists
# the ticks to run: GOLDEN_TICKS, else the script's "# golden-ticks N" line, else 10800
ticks_of()  { [ -n "${GOLDEN_TICKS:-}" ] && { echo "$GOLDEN_TICKS"; return; }
              sed -n 's/^# golden-ticks \([0-9]*\)$/\1/p' "$(script_of "$1")" | grep . || echo 10800; }

echo "golden: building deterministic variant ($BIN)"
mkdir -p $GOLDEN_OBJ
# (the Makefile's golden-bin target; make check has already built it)
make -s -j"$(nproc 2>/dev/null || echo 4)" golden-bin seed >$GOLDEN_OBJ/build.log 2>&1 || {
	echo "golden: build failed:" >&2; grep -E 'error' -A3 $GOLDEN_OBJ/build.log >&2; exit 1; }

run_once() {   # $1 = scenario, $2 = output hash file
	local dir start end conf TICKS
	TICKS=$(ticks_of "$1")
	dir=$(mktemp -d "${TMPDIR:-/tmp}/golden.XXXXXX")
	cp .obj/seed/world.db data/badnames.txt data/badwords.txt "$dir/"
	conf=$(conf_of "$1")
	[ ! -f "$conf" ] || cp "$conf" "$dir/server.conf"
	start=$(date +%s%N)
	(cd "$dir" && "$OLDPWD/$BIN" simulate --ticks "$TICKS" --seed "$SEED" --script "$OLDPWD/$(script_of "$1")" \
	   --capture "$dir/capture.bin" --world-out "$dir/world" > "$dir/sim.log" 2>&1) || {
		echo "golden: $1: simulation failed, log: $dir/sim.log" >&2; tail -20 "$dir/sim.log" >&2; exit 1; }
	end=$(date +%s%N)
	(cd "$dir" && sha256sum world/*.dat
	 echo "$(sha256sum < capture.bin | cut -d' ' -f1)  <sent-to-players>") > "$2"
	echo "golden: $1: logins in run: $(grep -c 'Created new character\|Login successful' "$dir/sim.log" || true)," \
	     "$(( TICKS * 1000000000 / (end - start + 1) )) ticks/s"
	if [ "${KEEP_RUNDIR:-0}" = 1 ]; then echo "golden: $1: run dir kept: $dir"; else rm -rf "$dir"; fi
}

OUT=$(mktemp)
trap 'rm -f "$OUT" "$OUT.2"' EXIT
FAILED=0
for sc in $SCENARIOS; do
	REF=$(ref_of $sc)
	echo "golden: $sc: simulating $(ticks_of $sc) ticks, seed $SEED"
	run_once $sc "$OUT"

	if [ $TWICE = 1 ]; then
		run_once $sc "$OUT.2"
		if ! diff -q "$OUT" "$OUT.2" >/dev/null; then
			echo "golden: $sc: FAIL - two runs of the same build differ (nondeterminism):" >&2
			diff "$OUT" "$OUT.2" >&2 || true
			exit 1
		fi
		echo "golden: $sc: deterministic (two runs identical)"
	fi

	if [ $MODE = record ]; then
		{ echo "# golden reference ($sc): $(ticks_of $sc) ticks, seed $SEED, recorded $(date -u +%F) from $(git rev-parse --short HEAD)$(git diff --quiet || echo +changes)"; cat "$OUT"; } > "$REF"
		echo "golden: $sc: reference recorded in $REF ($(grep -vc '^#' "$REF") hashes)"
		continue
	fi

	if [ ! -f "$REF" ]; then
		echo "golden: $sc: no reference yet; run $0 --record first" >&2; FAILED=1; continue
	fi
	if diff <(grep -v '^#' "$REF") "$OUT" > /dev/null; then
		echo "golden: $sc: OK - $(grep -vc '^#' "$REF") hashes match the reference"
	else
		echo "golden: $sc: FAIL - results differ from the reference (tests/golden/bisect.sh finds the tick):" >&2
		diff <(grep -v '^#' "$REF") "$OUT" >&2 || true
		FAILED=1
	fi
done
exit $FAILED
