#!/bin/sh
# Screen replay check (make check-screens / make record-screens).
#
#   check.sh [--record] [--twice] <replay binary> <game folder>
#
# Plays tests/screens/capture.bin through the client (replay.c), with the
# mouse and keyboard input of tests/screens/input.txt, and compares
# the hash of every frame with tests/screens/reference.txt; --record writes
# the reference instead (only for a deliberate change of the picture).
# REPLAY_FRAMES=<dir> also keeps every 50th frame as a picture to look at.
set -eu

MODE=compare
TWICE=0
while [ $# -gt 0 ]; do
	case "$1" in
		--record) MODE=record; shift ;;
		--twice)  TWICE=1; shift ;;
		*) break ;;
	esac
done
[ $# -eq 2 ] || { echo "usage: $0 [--record] [--twice] <replay binary> <game folder>" >&2; exit 2; }

HERE=$(cd "$(dirname "$0")" && pwd)
BIN=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
GAME=$(cd "$2" && pwd)
REF=$HERE/reference.txt

run_once() {   # $1 = output file
	dir=$(mktemp -d "${TMPDIR:-/tmp}/screens.XXXXXX")
	(cd "$dir" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy REPLAY_GAME="$GAME" \
		REPLAY_CAPTURE="$HERE/capture.bin" REPLAY_INPUT="$HERE/input.txt" REPLAY_OUT="$1" "$BIN" > "$dir/replay.log" 2>&1) || {
		echo "check-screens: replay failed:" >&2; cat "$dir/replay.log" >&2; rm -rf "$dir"; exit 1; }
	tail -1 "$dir/replay.log"
	rm -rf "$dir"
}

out=$(mktemp "${TMPDIR:-/tmp}/screens-out.XXXXXX")
trap 'rm -f "$out" "$out.2"' EXIT
run_once "$out"

if [ $TWICE = 1 ]; then
	run_once "$out.2"
	cmp -s "$out" "$out.2" || { echo "check-screens: two runs differ (not deterministic)" >&2; exit 1; }
	echo "check-screens: two runs identical"
fi

if [ $MODE = record ]; then
	cp "$out" "$REF"
	echo "check-screens: recorded $(wc -l < "$REF") frames in $REF"
	exit 0
fi

if cmp -s "$out" "$REF"; then
	echo "check-screens: OK ($(wc -l < "$REF") frames identical)"
else
	echo "check-screens: FAILED, frames differ from the reference:" >&2
	diff "$REF" "$out" | head -20 >&2
	exit 1
fi
