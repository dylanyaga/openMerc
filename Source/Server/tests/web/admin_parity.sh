#!/bin/bash
# The admin app against acct.cgi (see admin_parity.py), on a running
# merc-server with a copy of the repo's world.
#
#   tests/web/admin_parity.sh [merc-server] [acct.cgi]
#
# Environment: ADMIN_PORT (game, default 15559), ADMIN_WEB_PORT (18559).
set -euo pipefail
cd "$(dirname "$0")/../.."
SERVER=$(realpath "${1:-./merc-server}")
ACCT=$(realpath "${2:-./acct.cgi}")
PORT=${ADMIN_PORT:-15559}
WEB=${ADMIN_WEB_PORT:-18559}
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-admin.XXXXXX")
PID=
cleanup() {
	[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null || true
	rm -rf "$RUN"
}
trap cleanup EXIT
mkdir -p "$RUN/.dat" "$RUN/.save"
cp --reflink=auto .dat/*.dat "$RUN/.dat/"
cp badnames.txt badwords.txt "$RUN/"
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
python3 -I tests/web/admin_parity.py "$ACCT" "$RUN" "$WEB" || { tail -20 "$RUN/console.log"; exit 1; }
kill -INT "$PID"
wait "$PID"
PID=
