#!/bin/bash
# Golden-run test for the server refactoring (see tests/README.md): builds a deterministic variant of the current server, runs
# `merc-server simulate` on a throwaway copy of the repo's .dat world with the
# scripted players in tests/golden/golden.sim, and compares SHA-256 hashes of every
# resulting file and of everything sent to the players against a recorded
# reference.
#
#   tests/golden/golden.sh            compare against tests/golden/reference.txt
#   tests/golden/golden.sh --record   (re)record the reference from the current code
#   tests/golden/golden.sh --twice    also run twice and check the run is deterministic
#   tests/golden/golden.sh --sqlite   the players in world.db (storage = sqlite, after
#                                     import-dat): what the players are sent must match
#                                     the reference (the .dat files differ: loading from
#                                     the database zeroes the bytes after string NULs)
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
# The reference depends on the repo's .dat snapshot: re-record after
# committing new world data.

set -euo pipefail
cd "$(dirname "$0")/../.."

TICKS=${GOLDEN_TICKS:-10800}
SEED=${GOLDEN_SEED:-1}
REF=tests/golden/reference.txt
GOLDEN_OBJ=.obj/golden
BIN=$GOLDEN_OBJ/merc-server
MODE=compare
TWICE=0
SQLITE=0
for a in "$@"; do
	case "$a" in
		--record) MODE=record ;;
		--twice)  TWICE=1 ;;
		--sqlite) SQLITE=1 ;;
		*) echo "usage: $0 [--record] [--twice] [--sqlite]" >&2; exit 2 ;;
	esac
done

[ $SQLITE = 1 ] && [ $MODE = record ] && { echo "golden: --record records the dat run; not with --sqlite" >&2; exit 2; }

echo "golden: building deterministic variant ($BIN)"
mkdir -p $GOLDEN_OBJ
# (the Makefile's golden-bin target; make check has already built it)
make -s -j"$(nproc 2>/dev/null || echo 4)" golden-bin >$GOLDEN_OBJ/build.log 2>&1 || {
	echo "golden: build failed:" >&2; grep -E 'error' -A3 $GOLDEN_OBJ/build.log >&2; exit 1; }

run_once() {   # $1 = output hash file
	local dir
	dir=$(mktemp -d "${TMPDIR:-/tmp}/golden.XXXXXX")
	cp -r .dat badnames.txt badwords.txt "$dir/"
	if [ $SQLITE = 1 ]; then
		(cd "$dir" && "$OLDPWD/$BIN" import-dat --yes > import.log 2>&1 && echo "storage = sqlite" > server.conf) || {
			echo "golden: import-dat failed:" >&2; cat "$dir/import.log" >&2; exit 1; }
	fi
	(cd "$dir" && "$OLDPWD/$BIN" simulate --ticks "$TICKS" --seed "$SEED" --script "$OLDPWD/tests/golden/golden.sim" --capture "$dir/capture.bin" > "$dir/sim.log" 2>&1) || {
		echo "golden: simulation failed, log: $dir/sim.log" >&2; tail -20 "$dir/sim.log" >&2; exit 1; }
	(cd "$dir" && if [ $SQLITE = 0 ]; then find . -type f ! -name sim.log ! -name capture.bin -printf '%P\n' | sort | xargs -d '\n' sha256sum; fi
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
if [ $SQLITE = 1 ]; then
	if diff <(grep '<sent-to-players>' "$REF") "$OUT" > /dev/null; then
		echo "golden: OK (sqlite) - what the players were sent matches the reference"
		exit 0
	fi
	echo "golden: FAIL (sqlite) - the players were sent something else than with the reference" >&2
	exit 1
fi
if diff <(grep -v '^#' "$REF") "$OUT" > /dev/null; then
	echo "golden: OK - $(grep -vc '^#' "$REF") hashes match the reference"
else
	echo "golden: FAIL - results differ from the reference:" >&2
	diff <(grep -v '^#' "$REF") "$OUT" >&2 || true
	exit 1
fi
