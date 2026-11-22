#!/bin/bash
# The web world editor (acct.cgi) is read-only while the game server is not
# running: it says so, refuses the steps that change the world, and writes
# nothing at all. With a running server (a process named merc-server in
# server.pid) the same request changes the world.
#
#   tests/web/editor_test.sh [acct.cgi]
#
# The "server" is a copy of bash called merc-server (waiting on a sleep):
# /proc/<pid>/comm is what the editor checks, as `merc-server status` does.

set -euo pipefail
cd "$(dirname "$0")/../.."

CGI=$(realpath "${1:-./acct.cgi}")
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-editor.XXXXXX")
FAKE=
cleanup() {
	[ -n "$FAKE" ] && kill "$FAKE" 2>/dev/null || true
	rm -rf "$RUN"
}
trap cleanup EXIT

fail() { echo "editor_test: FAIL - $*" >&2; exit 1; }

mkdir -p "$RUN/.dat"
cp --reflink=auto .dat/*.dat "$RUN/.dat/"

editor() {      # $1 = query string; the page on stdout
	MERC_DATA_DIR="$RUN" REQUEST_METHOD=GET QUERY_STRING="$1" "$CGI" 2>/dev/null
}
hashes() { (cd "$RUN" && sha256sum .dat/*.dat); }
used() {        # the used byte of character template $1
	python3 -I -c 'import sys; d=open(sys.argv[1],"rb").read(); print(d[int(sys.argv[2])*3605])' "$RUN/.dat/tchar.dat" "$1"
}

[ -x "$CGI" ] || fail "no editor binary: $CGI"
T=2
[ "$(used $T)" != 0 ] || fail "template $T is not in use in the test world"
BEFORE=$(hashes)

# no server: the main page and a view say read-only; a delete is refused
grep -q "Read-only: the game server is not running" <<<"$(editor "")" || fail "main page without server: no read-only notice"
grep -q "Read-only" <<<"$(editor "step=13&cn=$T")" || fail "template view without server: no read-only notice"
grep -q "Not saved: the game server is not running" <<<"$(editor "step=12&cn=$T")" || fail "delete without server was not refused"
[ "$(hashes)" = "$BEFORE" ] || fail "the editor wrote to the world without a server"

# a stale server.pid (a live process that isn't merc-server) counts as not running
echo $$ > "$RUN/server.pid"
grep -q "Not saved" <<<"$(editor "step=12&cn=$T")" || fail "a stale server.pid was taken for a running server"
[ "$(hashes)" = "$BEFORE" ] || fail "the editor wrote to the world with a stale server.pid"

# a running server: the delete goes through
cp "$(command -v bash)" "$RUN/merc-server"
"$RUN/merc-server" -c 'sleep 60; :' &
FAKE=$!
echo "$FAKE" > "$RUN/server.pid"
sleep 0.2
[ "$(cat /proc/$FAKE/comm)" = merc-server ] || fail "the fake server is not running as merc-server"
PAGE=$(editor "step=12&cn=$T")
grep -q "Read-only" <<<"$PAGE" && fail "read-only although the server runs"
grep -q "Done." <<<"$PAGE" || fail "delete with a running server did not say Done."
[ "$(used $T)" = 0 ] || fail "template $T was not deleted with a running server"

echo "editor_test: OK - read-only without a running server, editable with one"
