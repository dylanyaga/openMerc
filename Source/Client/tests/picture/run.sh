#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The picture tests (test_picture.cpp), and one start of the finished program,
# on SDL's "offscreen" screen with Mesa's software Vulkan (lavapipe): no display
# and no graphics card are needed.
#
#   tests/picture/run.sh <picture-tests> [<game folder>]     (make check-picture; without the folder only the tests)
#
# Without lavapipe (package mesa-vulkan-drivers) they are skipped, and said so.
set -euo pipefail

tests=$(realpath "$1")
game=${2:+$(realpath "$2")}
icd=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json /etc/vulkan/icd.d/lvp_icd*.json 2>/dev/null | head -1 || true)
if [ -z "$icd" ]; then
	echo "check-picture: SKIPPED, no software Vulkan here (install mesa-vulkan-drivers)"
	exit 0
fi
export VK_DRIVER_FILES=$icd VK_ICD_FILENAMES=$icd SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy
# a wrong call of the GPU ends the run instead of asking somebody what to do
export OPENMERC_GPU_DEBUG=1 SDL_ASSERT=abort

"$tests" --minimal </dev/null || { echo "check-picture: FAILED: $tests" >&2; exit 1; }

[ -n "$game" ] || exit 0

# the program itself, in a folder of links so that nobody's settings are touched: it saves its 5th frame, the setup
# screen's
work=$(mktemp -d "${TMPDIR:-/tmp}/merc-start.XXXXXX")
pid=
trap '[ -z "$pid" ] || kill "$pid" 2>/dev/null || true; rm -rf "$work"' EXIT
for f in "$game"/*; do
	case $(basename "$f") in
	openmerc) cp "$f" "$work/" ;; # (it looks for its files beside itself, so it cannot be a link)
	*.toml | *.moa | *.dat.bak | screenshot.png) ;;
	*) ln -s "$f" "$work/" ;;
	esac
done
XDG_DATA_HOME=$work/data OPENMERC_GPU_DUMP=5 "$work/openmerc" >"$work/log" 2>&1 </dev/null &
pid=$!
for _ in $(seq 200); do
	[ ! -s "$work/screenshot.png" ] || break
	kill -0 "$pid" 2>/dev/null || break
	sleep 0.1
done
size=$(stat -c %s "$work/screenshot.png" 2>/dev/null || echo 0)
if [ "$size" -lt 20000 ]; then # an empty 800x600 picture is about 2 KB
	echo "check-picture: FAILED: the program did not draw its setup screen ($size bytes):" >&2
	cat "$work/log" >&2
	exit 1
fi
echo "check-picture: OK (the tests, and the program draws its setup screen)"
