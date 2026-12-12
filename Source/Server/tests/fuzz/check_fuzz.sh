#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# A short fuzz run of each target for make check-deep (tests/README.md):
#
#   tests/fuzz/check_fuzz.sh SECONDS TARGET...
#
# Runs make fuzz for SECONDS per target (on the target's corpus, so each
# run starts where the last one stopped) and fails when the run leaves a
# crash file it didn't find (.obj/fuzz/<target>/crash). The run's output
# goes to .obj/fuzz/<target>/deep.log.
set -eu

[ $# -ge 2 ] || { echo "usage: $0 SECONDS TARGET..." >&2; exit 2; }
secs=$1
shift
status=0
for target in "$@"; do
	dir=.obj/fuzz/$target
	mkdir -p "$dir/crash"
	before=$(ls "$dir/crash" | wc -l)
	if ! make fuzz FUZZ_TARGET="$target" FUZZ_TIME="$secs" > "$dir/deep.log" 2>&1; then
		echo "check-deep: fuzz $target failed:" >&2
		tail -20 "$dir/deep.log" >&2
		exit 1
	fi
	after=$(ls "$dir/crash" | wc -l)
	if [ "$after" -ne "$before" ]; then
		echo "check-deep: fuzz $target: $((after - before)) new crash file(s) in $dir/crash" >&2
		status=1
	else
		echo "check-deep: fuzz $target: $secs s, no crash ($(grep -E '^#' "$dir/deep.log" | tail -1 | cut -d' ' -f1-4))"
	fi
done
exit $status
