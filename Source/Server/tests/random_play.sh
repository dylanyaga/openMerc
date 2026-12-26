#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# random_play.sh RUN-TESTS GAMES ACTIONS [SEED] [JOBS]
#
# Games of random play that nobody played before: with each seed one of each kind (on a blank world, in the shipped one,
# there with a god; test_random_play.cpp, test_random_world.cpp), in a process of its own, JOBS side by side. The first
# seed comes from the clock when none is given. Each game that breaks a rule is told with its seed and the few actions it
# takes; exit status 1 if there was one. `make play` runs it. KIND='random play:*' plays only one kind.
set -u
bin=$1 games=$2 actions=$3 seed=${4:-} jobs=${5:-6}
seed=${seed:-$(($(date +%s) % 1000000000))}
out=$(mktemp -d) || exit 1
trap 'rm -rf "$out"' EXIT

echo "random play: $games seeds from $seed, $actions actions"
export PLAY_GAMES=1 PLAY_ACTIONS=$actions KIND="${KIND:-random play*}" bin out
seq "$seed" $((seed + games - 1)) | xargs -P "$jobs" -I{} sh -c \
	'PLAY_SEED={} "$bin" -ns -tc="$KIND" -nc > "$out/{}" 2>&1 < /dev/null || mv "$out/{}" "$out/{}.bad"'

bad=$(find "$out" -name '*.bad' | sort)
if [ -n "$bad" ]; then
	# shellcheck disable=SC2086
	cat $bad
	echo "random play: $(echo "$bad" | wc -l) of $games seeds broke a rule; again with make play FIRST=N GAMES=1 ACTIONS=$actions"
	exit 1
fi
# a run without a single game would look the same
[ "$(grep -l 'Status: SUCCESS' "$out"/* | wc -l)" = "$games" ] || { echo "random play: not every seed was played"; exit 1; }
echo "random play: all $games seeds good"
