#!/bin/bash
# Run the Windows client on Linux under Wine (to test the Windows build;
# Linux players use the native client: make PLATFORM=linux run).
#
#   Source/Client/run_wine.sh [client-dir]     (default: Source/Client/build/openMerc)
#
# Uses its own Wine prefix (~/.local/share/wineprefixes/openmerc) so it does
# not touch ~/.wine. The client connects to 127.0.0.1:5555 (hard-coded);
# start the server first, e.g. `make run` in Source/Server.

set -euo pipefail
DIR=$(realpath "${1:-$(dirname "$0")/build/openMerc}")
export WINEPREFIX=${WINEPREFIX:-$HOME/.local/share/wineprefixes/openmerc}
export WINEDEBUG=${WINEDEBUG:--all}

command -v wine >/dev/null || { echo "wine is not installed (sudo apt install wine)" >&2; exit 1; }
[ -d "$WINEPREFIX" ] || { mkdir -p "$(dirname "$WINEPREFIX")"; wineboot -i; }

cd "$DIR"
exec wine openMerc.exe
