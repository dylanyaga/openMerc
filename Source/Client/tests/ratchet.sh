#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The ratchet for the move to classes: counts, per object of the Linux
# build, the writable variables that live outside an object (and, per
# source file, the drawing calls outside the renderer), and fails if
# any count went up compared with tests/ratchet.txt. It also fails when a
# count went down but the file wasn't updated (--update), so the numbers
# are locked in as they fall.
#
#   tests/ratchet.sh [BUILD]            compare (make test; BUILD defaults to build/obj/linux)
#   tests/ratchet.sh --update [BUILD]   write the current counts to tests/ratchet.txt
#   tests/ratchet.sh --summary [BUILD]  the totals per kind
#
# Kinds (read with nm from the compiled objects, so nothing is guessed):
#   global   writable variables visible to other files (nm B/D)
#   static   writable file statics and function-local statics (nm b/d)
#   draws    calls into the renderer (app().renderer->, but not the canvas size
#            width()/height()) outside src/gfx/ and the *_view.cpp files,
#            read from the source: game, protocol and input logic draw nothing,
#            so only the display code that still shares a file with logic has
#            some, and those counts fall as the files are split
# Constants (nm R/r, and the .data.rel.ro tables that hold addresses), the two roots (the_app, the_client: app/app.h,
# app/client_root.h), zlib and libpng are not counted.
set -euo pipefail
cd "$(dirname "$0")/.."

mode=check
case "${1:-}" in
--update) mode=update; shift ;;
--summary) mode=summary; shift ;;
esac
build=${1:-build/obj/linux}
ref=tests/ratchet.txt

count() {
	find "$build" -name '*.o' -not -path '*/zlib/*' -not -path '*/libpng/*' | sort | while read -r o; do
		name=${o#"$build"/}
		nm -C -f sysv "$o" | awk -F'|' -v f="src/${name%.o}.cpp" '
			{ n = $1; c = $3; sec = $7; gsub(/ /, "", c); gsub(/ /, "", sec); sub(/ +$/, "", n) }
			sec ~ /rel\.ro/ { next } # a constant table that holds addresses
			c ~ /^[BD]$/ && n !~ /^the_(app|client)$/ { g++ }
			c ~ /^[bd]$/ && n !~ /^(\.|guard variable)/ { s++ }
			END {
				if (g) print f, "global", g
				if (s) print f, "static", s
			}'
	done
	find src -name '*.cpp' -not -path 'src/gfx/*' -not -name '*_view.cpp' | sort | while read -r f; do
		n=$({ grep -oE 'renderer->[a-z_]+' "$f" || true; } | grep -cvE '>(width|height)$' || true)
		if [ "$n" -gt 0 ]; then echo "$f draws $n"; fi
	done
}

now=$(mktemp)
trap 'rm -f "$now"' EXIT
count >"$now"
if [ ! -s "$now" ]; then
	echo "ratchet: no objects in $build (build first)" >&2
	exit 1
fi

case $mode in
update)
	{
		echo "# tests/ratchet.sh --update: per file, the variables left to move into objects and the drawing calls outside the renderer (only goes down)"
		cat "$now"
	} >"$ref"
	echo "ratchet: wrote $ref"
	exit 0
	;;
summary)
	awk '{ t[$2] += $3 } END { for (k in t) print k, t[k] }' "$now" | sort
	exit 0
	;;
esac

fail=0
# a count above the reference, or a file/kind that is new
while read -r file kind n; do
	old=$(awk -v f="$file" -v k="$kind" '$1 == f && $2 == k { print $3 }' "$ref")
	if [ -z "$old" ]; then
		echo "ratchet: $file has $n $kind, none allowed"
		fail=1
	elif [ "$n" -gt "$old" ]; then
		echo "ratchet: $file $kind rose from $old to $n"
		fail=1
	elif [ "$n" -lt "$old" ]; then
		echo "ratchet: $file $kind fell from $old to $n: lock it in with tests/ratchet.sh --update"
		fail=1
	fi
done <"$now"
# a count that fell to zero
while read -r file kind old; do
	grep -q "^$file $kind " "$now" || {
		echo "ratchet: $file $kind fell from $old to 0: lock it in with tests/ratchet.sh --update"
		fail=1
	}
done < <(grep -v '^#' "$ref")
[ $fail -eq 0 ] && echo "ratchet: OK" || exit 1
