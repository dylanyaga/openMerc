#!/bin/sh
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Regenerates gen/merc.pb.c and gen/merc.pb.h from merc.proto with the pinned
# nanopb generator (a venv under build/, made on first use; needs python3 with
# venv and network access once). The generated files are committed, so a
# normal build needs none of this.
#   generate.sh          write gen/
#   generate.sh --check  fail if gen/ is not what merc.proto generates
set -eu
NANOPB_VERSION=0.4.9.3
here=$(cd "$(dirname "$0")" && pwd)
venv=${MERC_PROTO_VENV:-"$here/../../../build/proto-venv"}
if [ ! -x "$venv/bin/nanopb_generator" ]; then
    python3 -m venv "$venv"
    "$venv/bin/pip" install -q "nanopb==$NANOPB_VERSION" grpcio-tools
fi
out=$here/gen
[ "${1:-}" = "--check" ] && out=$(mktemp -d)
mkdir -p "$out"
(cd "$here" && "$venv/bin/nanopb_generator" -q -I . -D "$out" -f merc.options merc.proto)
if [ "${1:-}" = "--check" ]; then
    for f in merc.pb.c merc.pb.h; do
        cmp -s "$out/$f" "$here/gen/$f" || { echo "gen/$f is stale: run make proto" >&2; rm -rf "$out"; exit 1; }
    done
    rm -rf "$out"
fi
