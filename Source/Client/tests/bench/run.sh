#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# How long the client takes to draw (tests/bench/bench.cpp), on the graphics card if there is a display, else (or with
# SOFTWARE=1) with Mesa's software Vulkan.
#
#   tests/bench/run.sh BENCH_PROGRAM GAME_FOLDER [PICTURE_FOLDER]     (make bench [PICTURES=FOLDER] [SOFTWARE=1])
set -euo pipefail

bench=$(realpath "$1")
game=$(realpath "$2")
pictures=${3:+$(realpath "$3")}
here=$(dirname "$(realpath "$0")")
content=$(realpath "$here/../../../Server/content")
work=$(mktemp -d "${TMPDIR:-/tmp}/merc-bench.XXXXXX")
trap 'rm -rf "$work"' EXIT

python3 -I "$here/map_tiles.py" "$content" ${TOWN:-556 500} >"$work/town" &
python3 -I "$here/map_tiles.py" "$content" 573 262 >"$work/forest" &
python3 -I "$here/map_tiles.py" "$content" ${DUNGEON:-432 368} >"$work/dungeon" &
python3 -I "$here/map_tiles.py" "$content" ${MIRROR:-542 531} >"$work/mirror" &
wait
if [ -n "${SOFTWARE:-}" ] || [ -z "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
	icd=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1)
	export VK_DRIVER_FILES=$icd VK_ICD_FILENAMES=$icd SDL_VIDEO_DRIVER=offscreen
fi
cd "$game"
"$bench" "$game" "$work/town" "$work/forest" "$work/dungeon" "$work/mirror" ${pictures:+"$pictures"} </dev/null
