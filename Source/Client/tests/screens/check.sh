#!/bin/sh
# Screen replay check (make check-screens / make record-screens).
#
#   check.sh [--record|--run-only] [--twice] <replay binary> <game folder>
#
# Plays tests/screens/capture.bin through the client (replay.c), with the
# mouse and keyboard input of tests/screens/input.txt, in each layout: the
# classic 800x600 interface (reference.txt) and the modern one at 1920x1080
# and 1366x768 (reference-<size>.txt), and compares the hash of every frame
# with the reference; the same run's events (what the client sends, which
# sounds and cursors it uses: events*.txt) are compared the same way;
# --record writes the references instead (only for a
# deliberate change of the picture).
# REPLAY_FRAMES=<dir> also keeps every 50th frame as a picture to look at.
set -eu

MODE=compare
TWICE=0
while [ $# -gt 0 ]; do
	case "$1" in
		--record) MODE=record; shift ;;
		--run-only) MODE=run; shift ;;
		--twice)  TWICE=1; shift ;;
		*) break ;;
	esac
done
[ $# -eq 2 ] || { echo "usage: $0 [--record|--run-only] [--twice] <replay binary> <game folder>" >&2; exit 2; }

HERE=$(cd "$(dirname "$0")" && pwd)
BIN=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
GAME=$(cd "$2" && pwd)
LAYOUTS="classic 1920x1080 1366x768"

run_once() {   # $1 = output file (events: $1.ev), $2 = layout
	dir=$(mktemp -d "${TMPDIR:-/tmp}/screens.XXXXXX")
	size=; [ "$2" = classic ] || size=$2
	(cd "$dir" && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy XDG_DATA_HOME="$dir/data" REPLAY_WORK="$dir" REPLAY_GAME="$GAME" REPLAY_SIZE="$size" \
		REPLAY_CAPTURE="$HERE/capture.bin" REPLAY_INPUT="$HERE/input.txt" REPLAY_OUT="$1" REPLAY_EVENTS="$1.ev" REPLAY_SETUP="$1.setup" REPLAY_SETUP_INPUT="$HERE/setup-input.txt" "$BIN" > "$dir/replay.log" 2>&1) || {
		echo "check-screens: replay failed:" >&2; cat "$dir/replay.log" >&2; rm -rf "$dir"; exit 1; }
	rm -rf "$dir"
}

status=0
for layout in $LAYOUTS; do
	if [ "$layout" = classic ]; then REF=$HERE/reference.txt; else REF=$HERE/reference-$layout.txt; fi
	out=$(mktemp "${TMPDIR:-/tmp}/screens-out.XXXXXX")
	run_once "$out" "$layout"
	if [ $TWICE = 1 ]; then
		run_once "$out.2" "$layout"
		cmp -s "$out" "$out.2" && cmp -s "$out.ev" "$out.2.ev" && cmp -s "$out.setup" "$out.2.setup" || { echo "check-screens: $layout: two runs differ (not deterministic)" >&2; exit 1; }
	fi
	if [ "$layout" = classic ]; then EVREF=$HERE/events.txt; else EVREF=$HERE/events-$layout.txt; fi
	if [ $MODE = run ]; then
		echo "check-screens: $layout: ran ($(wc -l < "$out") frames, $(wc -l < "$out.ev") events)"
	elif [ $MODE = record ]; then
		cp "$out" "$REF"
		cp "$out.ev" "$EVREF"
		cp "$out.setup" "$HERE/setup.txt"
		echo "check-screens: $layout: recorded $(wc -l < "$REF") frames, $(wc -l < "$EVREF") events"
	elif cmp -s "$out" "$REF" && cmp -s "$out.ev" "$EVREF" && cmp -s "$out.setup" "$HERE/setup.txt"; then
		echo "check-screens: $layout: OK ($(wc -l < "$REF") frames, $(wc -l < "$EVREF") events identical)"
	else
		echo "check-screens: $layout: FAILED, frames or events differ from $(basename "$REF") / $(basename "$EVREF"):" >&2
		diff "$REF" "$out" | head -6 >&2
		diff "$EVREF" "$out.ev" | head -6 >&2
		diff "$HERE/setup.txt" "$out.setup" | head -6 >&2
		status=1
	fi
	rm -f "$out" "$out.2" "$out.ev" "$out.2.ev" "$out.setup" "$out.2.setup"
done
exit $status
