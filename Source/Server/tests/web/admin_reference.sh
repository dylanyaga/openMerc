#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The admin app (see admin_reference.py) on a running merc-server with a
# copy of the test world (.obj/testworld, make testworld).
#
#   tests/web/admin_reference.sh [merc-server] [--record]
#
# Environment: ADMIN_PORT (game, default 15559), ADMIN_WEB_PORT (18559).
set -euo pipefail
cd "$(dirname "$0")/../.."
SERVER=$(realpath "${1:-./merc-server}")
PORT=${ADMIN_PORT:-15559}
WEB=${ADMIN_WEB_PORT:-18559}
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-admin.XXXXXX")
PID=
cleanup() {
	[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null || true
	rm -rf "$RUN"
}
trap cleanup EXIT
[ -f .obj/testworld/world.db ] || { echo "no test world: make testworld" >&2; exit 1; }
mkdir -p "$RUN/.save"
cp --reflink=auto .obj/testworld/world.db "$RUN/"
cp data/badnames.txt data/badwords.txt "$RUN/"
echo "web_port = $WEB" > "$RUN/server.conf"
echo "the boss's password" | "$SERVER" --data-dir "$RUN" admin-user add boss admin >/dev/null 2>&1
echo "the maker's password" | "$SERVER" --data-dir "$RUN" admin-user add maker builder >/dev/null 2>&1
echo "the mod's password" | "$SERVER" --data-dir "$RUN" admin-user add mod moderator >/dev/null 2>&1
(cd "$RUN" && MERC_PORT=$PORT exec "$SERVER" serve) > "$RUN/console.log" 2>&1 < /dev/null &
PID=$!
for _ in $(seq 1 60); do
	curl -sf "http://127.0.0.1:$WEB/api/status" -o /dev/null && break
	sleep 0.5
done
python3 -I tests/web/admin_reference.py "$RUN" "$WEB" "${@:2}" || { tail -20 "$RUN/console.log"; exit 1; }
kill -INT "$PID"
wait "$PID"
PID=
