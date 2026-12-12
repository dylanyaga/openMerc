#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# The public web site end to end: build it (site/build.py fails on broken
# links), serve it from a real merc-server on a copy of the test world (.obj/testworld),
# fetch every page, follow the old info.cgi addresses, and - if Chrome is
# installed - render the live pages headless to see them filled from the API.
#
#   tests/web/site_test.sh [merc-server]
#
# Environment: SITE_PORT (game, default 15558), SITE_WEB_PORT (web, 18558).
set -euo pipefail
cd "$(dirname "$0")/../.."

SERVER=$(realpath "${1:-./merc-server}")
PORT=${SITE_PORT:-15558}
WEB=${SITE_WEB_PORT:-18558}
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-site.XXXXXX")
PID=
cleanup() {
	[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null || true
	rm -rf "$RUN"
}
trap cleanup EXIT
fail() { echo "site_test: FAIL - $*" >&2; tail -20 "$RUN/console.log" >&2 || true; exit 1; }

[ -f .obj/testworld/world.db ] || { echo "no test world: make testworld" >&2; exit 1; }
cp --reflink=auto .obj/testworld/world.db "$RUN/"
cp data/badnames.txt data/badwords.txt "$RUN/"
python3 -I site/build.py site "$RUN/web" >/dev/null || fail "the site does not build"
echo "web_port = $WEB" > "$RUN/server.conf"
(cd "$RUN" && MERC_PORT=$PORT exec "$SERVER" serve) > "$RUN/console.log" 2>&1 < /dev/null &
PID=$!
URL="http://127.0.0.1:$WEB"
for _ in $(seq 1 60); do
	curl -sf "$URL/" -o /dev/null && break
	sleep 0.5
done

pages=0
for f in "$RUN"/web/*.html; do
	curl -sf "$URL/$(basename "$f")" -o /dev/null || fail "$(basename "$f") not served"
	pages=$((pages + 1))
done
for asset in style.css site.js favicon.ico gfx/logo.gif admin/index.html admin/admin.js admin/admin.css; do
	curl -sf "$URL/$asset" -o /dev/null || fail "$asset not served"
done
[ "$(curl -s -o /dev/null -w '%{redirect_url}' "$URL/cgi-bin/info.cgi?who")" = "$URL/who.html" ] || fail "info.cgi?who does not lead to who.html"
[ "$(curl -s -o /dev/null -w '%{redirect_url}' "$URL/cgi-bin/info.cgi?cn=5")" = "$URL/character.html?cn=5" ] || fail "info.cgi?cn= does not lead to character.html"
[ "$(curl -s -o /dev/null -w '%{redirect_url}' "$URL/cgi-bin/info.cgi")" = "$URL/status.html" ] || fail "info.cgi does not lead to status.html"
TOP=$(curl -sf "$URL/api/top") || fail "/api/top"
NAME=$(python3 -I -c 'import json,sys; p=json.loads(sys.argv[1])["players"]; print(p[0]["name"] if p else "")' "$TOP")
CN=$(python3 -I -c 'import json,sys; p=json.loads(sys.argv[1])["players"]; print(p[0]["cn"] if p else "")' "$TOP")

CHROME=$(command -v google-chrome || command -v chromium || command -v chromium-browser || true)
rendered="no browser to render with"
if [ -n "$CHROME" ]; then
	dom() { "$CHROME" --headless=new --disable-gpu --no-first-run --user-data-dir="$RUN/chrome" \
	        --virtual-time-budget=4000 --dump-dom "$URL/$1" 2>/dev/null; }
	dom status.html | grep -q "players online" || fail "status.html is not filled from the API"
	dom rankings.html | grep -q ">$NAME<" || fail "rankings.html does not list $NAME"
	dom "character.html?cn=$CN" | grep -q "<h1>$NAME</h1>" || fail "character.html?cn=$CN does not show $NAME"
	dom who.html | grep -q "No players active right now" || fail "who.html is not filled from the API"
	dom internals.html | grep -q "<th>Name</th>" || fail "internals.html is not filled from the API"
	dom admin/index.html | grep -q ">Sign in</button>" || fail "admin/ does not show its sign-in form"
	rendered="live pages rendered in $(basename "$CHROME")"
fi

kill -INT "$PID"
wait "$PID" || fail "server exit status $?"
PID=
echo "site_test: OK - $pages pages served, old info.cgi addresses redirected, $rendered"
