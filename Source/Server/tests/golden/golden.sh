#!/bin/bash
# Golden-run test for the server refactoring (see tests/README.md): builds a deterministic variant of the current server, runs
# `merc-server simulate` on a throwaway copy of the fresh world (.obj/seed: make seed,
# content/ loaded and populated) with the scripted players in tests/golden/golden.sim,
# and compares SHA-256 hashes of the world at the end (simulate --world-out: every
# table in the original .dat layout) and of everything sent to the players against
# a recorded reference.
#
#   tests/golden/golden.sh            compare against tests/golden/reference.txt
#   tests/golden/golden.sh --record   (re)record the reference from the current code
#   tests/golden/golden.sh --twice    also run twice and check the run is deterministic
#
# Environment: GOLDEN_TICKS (default 10800 = 10 game minutes), GOLDEN_SEED (1),
# KEEP_RUNDIR=1 keeps the run directory.
#
# The golden binary is built with -ftrivial-auto-var-init=zero: the legacy
# packets used to carry uninitialised stack bytes (fixed in S6a: packet
# buffers are zeroed, and the normal build now sends the same bytes); the
# flag stays as a guard, so a leak brought back by later code shows up as
# nondeterminism here rather than as a changed reference. Production builds
# don't use it.
# The reference depends on content/ and on tests/golden/golden.sim (its re-login
# uses the keys the first character gets in this run): re-record after a
# deliberate change to either, or to behaviour.

set -euo pipefail
cd "$(dirname "$0")/../.."

TICKS=${GOLDEN_TICKS:-10800}
SEED=${GOLDEN_SEED:-1}
REF=tests/golden/reference.txt
GOLDEN_OBJ=.obj/golden
BIN=$GOLDEN_OBJ/merc-server
MODE=compare
TWICE=0
for a in "$@"; do
	case "$a" in
		--record) MODE=record ;;
		--twice)  TWICE=1 ;;
		*) echo "usage: $0 [--record] [--twice]" >&2; exit 2 ;;
	esac
done

echo "golden: building deterministic variant ($BIN)"
mkdir -p $GOLDEN_OBJ
# (the Makefile's golden-bin target; make check has already built it)
make -s -j"$(nproc 2>/dev/null || echo 4)" golden-bin seed >$GOLDEN_OBJ/build.log 2>&1 || {
	echo "golden: build failed:" >&2; grep -E 'error' -A3 $GOLDEN_OBJ/build.log >&2; exit 1; }

run_once() {   # $1 = output hash file
	local dir
	dir=$(mktemp -d "${TMPDIR:-/tmp}/golden.XXXXXX")
	cp .obj/seed/world.db data/badnames.txt data/badwords.txt "$dir/"
	(cd "$dir" && "$OLDPWD/$BIN" simulate --ticks "$TICKS" --seed "$SEED" --script "$OLDPWD/tests/golden/golden.sim" \
	   --capture "$dir/capture.bin" --world-out "$dir/world" > "$dir/sim.log" 2>&1) || {
		echo "golden: simulation failed, log: $dir/sim.log" >&2; tail -20 "$dir/sim.log" >&2; exit 1; }
	(cd "$dir" && sha256sum world/*.dat
	 echo "$(sha256sum < capture.bin | cut -d' ' -f1)  <sent-to-players>") > "$1"
	grep -c 'Created new character\|Login successful' "$dir/sim.log" | sed 's/^/golden: logins in run: /'
	if [ "${KEEP_RUNDIR:-0}" = 1 ]; then echo "golden: run dir kept: $dir"; else rm -rf "$dir"; fi
}

OUT=$(mktemp)
trap 'rm -f "$OUT" "$OUT.2"' EXIT
echo "golden: simulating $TICKS ticks, seed $SEED"
run_once "$OUT"

if [ $TWICE = 1 ]; then
	run_once "$OUT.2"
	if ! diff -q "$OUT" "$OUT.2" >/dev/null; then
		echo "golden: FAIL - two runs of the same build differ (nondeterminism):" >&2
		diff "$OUT" "$OUT.2" >&2 || true
		exit 1
	fi
	echo "golden: deterministic (two runs identical)"
fi

if [ $MODE = record ]; then
	mkdir -p "$(dirname "$REF")"
	{ echo "# golden reference: $TICKS ticks, seed $SEED, recorded $(date -u +%F) from $(git rev-parse --short HEAD)$(git diff --quiet || echo +changes)"; cat "$OUT"; } > "$REF"
	echo "golden: reference recorded in $REF ($(grep -vc '^#' "$REF") hashes)"
	exit 0
fi

[ -f "$REF" ] || { echo "golden: no reference yet; run $0 --record first" >&2; exit 2; }
TAG=
if diff <(grep -v '^#' "$REF") "$OUT" > /dev/null; then
	echo "golden: OK$TAG - $(grep -vc '^#' "$REF") hashes match the reference"
else
	echo "golden: FAIL$TAG - results differ from the reference:" >&2
	diff <(grep -v '^#' "$REF") "$OUT" >&2 || true
	exit 1
fi
