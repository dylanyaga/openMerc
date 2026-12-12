#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Verifies that the on-disk structs (mmapped .dat files, .moa saves) have
# exactly the same field offsets and sizes as the original i386 build.
#
#   tests/layout/check_layout.sh           compare current headers (native build) to the reference
#   tests/layout/check_layout.sh --regen   regenerate tests/layout/i386.ref from the v2-legacy tag
#
# The reference comes from compiling the v2-legacy headers with gcc -m32 and
# reading the layout from DWARF with gdb. That needs only gcc's i386 code
# generator, not the 32-bit libraries (no gcc-multilib required).
# Fields named _pad* are ignored: they make the i386 padding explicit.

set -euo pipefail
cd "$(dirname "$0")/../.."

STRUCTS="global map character item effect"
REF=tests/layout/i386.ref
TAG=v2-legacy
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

command -v gdb >/dev/null || { echo "check_layout: gdb is required" >&2; exit 2; }

dump_layout() { # object file -> normalized "struct field offset size" lines
	local obj=$1 s
	for s in $STRUCTS; do
		gdb -batch -ex "ptype /o struct $s" "$obj" 2>/dev/null |
		python3 -c '
import re, sys
s = sys.argv[1]
for line in sys.stdin:
    m = re.match(r"\s*/\*\s*(\d+)\s*\|\s*(\d+)\s*\*/\s*(.*?)(\w+)((?:\[\w*\])*);", line)
    if m:
        off, size, name = m.group(1), m.group(2), m.group(4)
        if not name.startswith("_pad"):
            print(f"{s} {name} {off} {size}")
        continue
    m = re.search(r"total size \(bytes\):\s*(\d+)", line)
    if m:
        print(f"{s} <sizeof> - {m.group(1)}")
' "$s"
	done
}

probe_src() {
	cat <<'EOF'
#include <time.h>
#include "gendefs.h"
#include "data.h"
struct global g; struct map m; struct character c; struct item i; struct effect e;
EOF
}

if [ "${1:-}" = "--regen" ]; then
	mkdir -p "$WORK/hdr" "$WORK/stub"
	for h in gendefs.h data.h; do
		git show "$TAG:Source/Server/$h" > "$WORK/hdr/$h"
	done
	echo 'typedef long time_t;' > "$WORK/stub/time.h"   # i386: 32-bit time_t
	probe_src > "$WORK/probe.c"
	gcc -m32 -g -c -nostdinc -I"$WORK/stub" -I"$WORK/hdr" "$WORK/probe.c" -o "$WORK/probe32.o"
	{
		echo "# i386 layout of the on-disk structs, generated from tag $TAG by tests/layout/check_layout.sh --regen"
		echo "# struct field offset size"
		dump_layout "$WORK/probe32.o"
	} > "$REF"
	echo "wrote $REF ($(grep -vc '^#' "$REF") entries)"
	exit 0
fi

probe_src > "$WORK/probe.cpp" # today's headers are C++
g++ -g -c -Isrc -I.. -Isrc/core "$WORK/probe.cpp" -o "$WORK/probe.o"
dump_layout "$WORK/probe.o" > "$WORK/current"
grep -v '^#' "$REF" > "$WORK/ref"

if diff -u --label "i386 reference" --label "current native build" "$WORK/ref" "$WORK/current"; then
	echo "check_layout: OK - $(wc -l < "$WORK/ref") fields/sizes match the i386 layout"
else
	echo "check_layout: FAIL - on-disk struct layout differs from the i386 build" >&2
	exit 1
fi
