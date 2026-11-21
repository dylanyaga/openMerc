#!/bin/bash
# Run the Windows client on Linux under Wine.
#
#   Source/Client/run_wine.sh [client-dir]     (default: Source/Client/openMerc)
#
# Uses its own Wine prefix (~/.local/share/wineprefixes/openmerc) so it does
# not touch ~/.wine, and forces Wine's built-in DirectDraw: the ddraw.dll /
# wined3d.dll bundled in the client folder are a Windows port of Wine's
# DirectDraw meant for modern Windows, not for use under Wine itself.
# The client connects to 127.0.0.1:5555 (hard-coded); start the server first,
# e.g. `make run` in Source/Server.

set -euo pipefail
DIR=$(realpath "${1:-$(dirname "$0")/openMerc}")
export WINEPREFIX=${WINEPREFIX:-$HOME/.local/share/wineprefixes/openmerc}
export WINEDLLOVERRIDES="ddraw=b;wined3d=b"
export WINEDEBUG=${WINEDEBUG:--all}

command -v wine >/dev/null || { echo "wine is not installed (sudo apt install wine)" >&2; exit 1; }
[ -d "$WINEPREFIX" ] || { mkdir -p "$(dirname "$WINEPREFIX")"; wineboot -i; }

cd "$DIR"
exec wine openMerc.exe
