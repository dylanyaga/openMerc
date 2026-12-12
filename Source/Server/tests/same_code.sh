#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Proves a refactoring changed no generated code (see tests/README.md): builds every server object into .obj/same/<label>, strips the
# debug info and compares the objects byte for byte.
#
#   tests/same_code.sh ref     build the reference (before the edit)
#   tests/same_code.sh check   build the current tree and compare with ref
set -euo pipefail
cd "$(dirname "$0")/.."
label=${1:?usage: same_code.sh ref|check}
out=.obj/same/$label
rm -rf "$out"
make -s -j"$(nproc)" OBJDIR="$out" SERVER_BIN="$out/merc-server" "$out/merc-server" >/dev/null
find "$out" -name '*.o' | while read -r o; do strip -g -o "$o.s" "$o"; done
[ "$label" = check ] || { echo "same_code: reference built in $out"; exit 0; }
diffs=0
# objects by their path under the build folder (src/game/do.o.s, ...)
while read -r b; do
	if [ ! -f "$out/$b" ]; then echo "only in ref: $b"; diffs=$((diffs+1));
	elif ! cmp -s ".obj/same/ref/$b" "$out/$b"; then echo "DIFFERS: ${b%.s}"; diffs=$((diffs+1)); fi
done < <(cd .obj/same/ref && find . -name '*.o.s' | sort)
while read -r b; do
	[ -f ".obj/same/ref/$b" ] || { echo "only in check: $b"; diffs=$((diffs+1)); }
done < <(cd "$out" && find . -name '*.o.s' | sort)
[ $diffs -eq 0 ] && echo "same_code: OK - all objects identical (debug info aside)" || { echo "same_code: $diffs object(s) differ"; exit 1; }
