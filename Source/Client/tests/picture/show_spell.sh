#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# How a spell looks, without a server and without a screen: the kind (a number of
# Source/Common/spell_visuals.h) on a character, at eight ages from left to right.
#
#   tests/picture/show_spell.sh KIND OUT.png
set -euo pipefail
[ $# -eq 2 ] || { echo "usage: $0 KIND OUT.png" >&2; exit 2; }
out=$(realpath -m "$2")
cd "$(dirname "$0")/../.."
make -s build/obj/test/picture-tests package >/dev/null
SHOW_SPELL=$1 SHOW_OUT=$out SHOW_GAME=$PWD/build/linux tests/picture/run.sh build/obj/test/picture-tests
echo "wrote $out"
