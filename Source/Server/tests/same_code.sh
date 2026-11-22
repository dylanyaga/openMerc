#!/bin/bash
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
for o in "$out"/*.o; do strip -g -o "$o.s" "$o"; done
[ "$label" = check ] || { echo "same_code: reference built in $out"; exit 0; }
diffs=0
for o in .obj/same/ref/*.o.s; do
	b=$(basename "$o")
	if [ ! -f "$out/$b" ]; then echo "only in ref: $b"; diffs=$((diffs+1));
	elif ! cmp -s "$o" "$out/$b"; then echo "DIFFERS: ${b%.s}"; diffs=$((diffs+1)); fi
done
for o in "$out"/*.o.s; do [ -f ".obj/same/ref/$(basename "$o")" ] || { echo "only in check: $(basename "$o")"; diffs=$((diffs+1)); }; done
[ $diffs -eq 0 ] && echo "same_code: OK - all objects identical (debug info aside)" || { echo "same_code: $diffs object(s) differ"; exit 1; }
