#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# A short run of each fuzzer for make test-deep: tests/fuzz/check_fuzz.sh SECONDS BINARY_DIR CORPUS_DIR
# Fails when a fuzzer stops on an input; that input is left in CORPUS_DIR/crash-*.
set -u
secs=$1 bin=$2 dir=$3
status=0
# the fuzzers' scratch folders: here, not in /tmp, and gone afterwards
export TMPDIR="$PWD/$dir/tmp"
case $dir in /*) TMPDIR="$dir/tmp" ;; esac
rm -rf "$TMPDIR"
mkdir -p "$TMPDIR"
for target in pack content; do
	mkdir -p "$dir/corpus/$target"
	seeds="$dir/seeds/$target"
	if "$bin/fuzz_$target" -max_total_time="$secs" -max_len=70000 -timeout=20 -artifact_prefix="$dir/crash-$target-" \
		"$dir/corpus/$target" "$seeds" > "$dir/$target.log" 2>&1; then
		echo "test-deep: fuzz $target: $secs s, no crash ($(grep -E '^Done' "$dir/$target.log" | tail -1))"
	else
		echo "test-deep: fuzz $target failed ($dir/$target.log):" >&2
		grep -m1 -E "ERROR|runtime error" "$dir/$target.log" >&2
		status=1
	fi
done
rm -rf "$TMPDIR"
exit $status
