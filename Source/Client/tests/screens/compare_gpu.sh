#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Plays the replay session twice, with the software renderer and with the GPU renderer, keeps every
# REPLAY_EVERY'th frame (default 10) of both as pictures and compares them (compare_gpu.py).
# Needs a display and a Vulkan GPU (a real window: not part of make test).
#   compare_gpu.sh <replay binary> <game folder> [size WxH, default 1920x1080] [compare_gpu.py options]
set -eu
[ $# -ge 2 ] || { echo "usage: $0 <replay binary> <game folder> [WxH] [compare options]" >&2; exit 2; }
HERE=$(cd "$(dirname "$0")" && pwd)
BIN=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
GAME=$(cd "$2" && pwd)
SIZE=${3:-1920x1080}
[ $# -ge 3 ] && shift 3 || shift 2
EVERY=${REPLAY_EVERY:-10}
OUT=$(mktemp -d "${TMPDIR:-/tmp}/compare-gpu.XXXXXX")

run() {   # $1 = soft|gpu, $2 = gpu flag, $3... = the video driver setting (env VAR=x, or env for none)
	kind=$1
	gpu=$2
	shift 2
	dir=$OUT/$kind-work
	mkdir -p "$dir" "$OUT/$kind"
	(cd "$dir" && REPLAY_GPU=$gpu REPLAY_FRAMES="$OUT/$kind" REPLAY_EVERY=$EVERY SDL_AUDIODRIVER=dummy XDG_DATA_HOME="$dir/data" REPLAY_WORK="$dir" REPLAY_GAME="$GAME" REPLAY_SIZE="$SIZE" \
		REPLAY_CAPTURE="$HERE/capture.bin" REPLAY_INPUT="$HERE/input.txt" REPLAY_OUT="$dir/out.txt" \
		"$@" "$BIN" > "$dir/replay.log" 2>&1) || {
		echo "compare_gpu: the $kind run failed:" >&2; cat "$dir/replay.log" >&2; exit 1; }
}
run soft 0 env SDL_VIDEODRIVER=dummy
run gpu 1 env
echo "frames in $OUT"
python3 -I "$HERE/compare_gpu.py" "$OUT/soft" "$OUT/gpu" --diffs "$OUT/diffs" "$@"
