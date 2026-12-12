#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# Run the Windows client on Linux under Wine (to test the Windows build;
# Linux players use the native client: make run).
#
#   Source/Client/run_wine.sh [client-dir]     (default: Source/Client/build/windows)
#
# Uses its own Wine prefix (~/.local/share/wineprefixes/openmerc) so it does
# not touch ~/.wine. The client connects to 127.0.0.1:5555 (hard-coded);
# start the server first, e.g. `make run` in Source/Server.

set -euo pipefail
DIR=$(realpath "${1:-$(dirname "$0")/build/windows}")
export WINEPREFIX=${WINEPREFIX:-$HOME/.local/share/wineprefixes/openmerc}
export WINEDEBUG=${WINEDEBUG:--all}

command -v wine >/dev/null || { echo "wine is not installed (sudo apt install wine)" >&2; exit 1; }
[ -d "$WINEPREFIX" ] || { mkdir -p "$(dirname "$WINEPREFIX")"; wineboot -i; }

cd "$DIR"
exec wine openMerc.exe
