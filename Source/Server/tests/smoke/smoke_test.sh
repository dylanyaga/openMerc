#!/bin/bash
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# End-to-end smoke test: run a server binary on a throwaway copy of the fresh
# world (.obj/seed, made by make seed: content/ loaded and populated), log in
# with tests/smoke/smoke_client.py over the real protocol, crash it (SIGKILL):
# the database must be intact and hold the character made before the crash,
# and serve must start from it at once (the next new character gets another
# slot); then shut down with SIGINT and check the shutdown was clean and saved
# the world.
#
#   tests/smoke/smoke_test.sh [server-binary] [seconds-of-ticks]
#
# seconds-of-ticks: each session reads that many seconds' worth of tick
# frames (18 a second), however long a busy machine takes to send them.
#
# Environment: SMOKE_PORT (default 15555), KEEP_RUNDIR=1 to keep the run dir,
# SMOKE_WORLD (default .obj/seed: a directory with world.db).

set -euo pipefail
cd "$(dirname "$0")/../.."

SERVER=$(realpath "${1:-./merc-server}")
SECONDS_OF_TICKS=${2:-5}
PORT=${SMOKE_PORT:-15555}
WORLD=${SMOKE_WORLD:-.obj/seed}
RUN=$(mktemp -d "${TMPDIR:-/tmp}/merc-smoke.XXXXXX")
PID=

cleanup() {
	[ -n "$PID" ] && kill -9 "$PID" 2>/dev/null || true
	if [ "${KEEP_RUNDIR:-0}" = 1 ]; then echo "run dir kept: $RUN"; else rm -rf "$RUN"; fi
}
trap cleanup EXIT

fail() {
	echo "smoke_test: FAIL - $*" >&2
	echo "---- last server output ----" >&2
	tail -40 "$RUN/console.log" >&2 || true
	exit 1
}

[ -x "$SERVER" ] || fail "server binary not found: $SERVER"
if (exec 3<>"/dev/tcp/127.0.0.1/$PORT") 2>/dev/null; then
	fail "port $PORT already in use (set SMOKE_PORT)"
fi

[ -f "$WORLD/world.db" ] || fail "no world in $WORLD (make seed)"
mkdir -p "$RUN/.save" "$RUN/.tmp"
cp --reflink=auto "$WORLD/world.db" "$RUN/"
cp data/badnames.txt data/badwords.txt "$RUN/"
echo "web_port = 0" > "$RUN/server.conf"    # several smoke tests run at once

# init turned on the switches of a new world: grave looting (bit 0) and closest enemy (bit 2), nothing else
[ -n "${SMOKE_WORLD:-}" ] || python3 -I -c '
import sqlite3, sys
flags = sqlite3.connect(sys.argv[1]).execute("SELECT flags FROM globals WHERE id=1").fetchone()[0]
sys.exit(0 if flags == (1 << 0 | 1 << 2) else 1)
' "$RUN/world.db" || fail "the new world does not have the switches init gives it"

echo "smoke_test: starting $(basename "$SERVER") on port $PORT in $RUN"
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=0:exitcode=99}
(cd "$RUN" && MERC_PORT=$PORT exec "$SERVER" serve) > "$RUN/console.log" 2>&1 &
PID=$!

python3 tests/smoke/smoke_client.py "$PORT" "$SECONDS_OF_TICKS" | tee "$RUN/client1.log" || fail "client session failed"
FIRST_CN=$(sed -n 's/.*new login OK - cn=\([0-9]*\).*/\1/p' "$RUN/client1.log")
kill -0 "$PID" 2>/dev/null || fail "server died during the session"

# crash: wait for the startup checkpoint, then SIGKILL
for _ in $(seq 1 120); do
	ls -d "$RUN"/.checkpoint/ckpt-* >/dev/null 2>&1 && break
	sleep 0.5
done
CKPTS=$(ls -d "$RUN"/.checkpoint/ckpt-* 2>/dev/null) || fail "no startup checkpoint after 60s"
kill -9 "$PID"
wait "$PID" 2>/dev/null || true
PID=

# the database is one consistent snapshot: intact, with the character
# (saved within a second of its login), and serve starts from it at once
python3 -I -c '
import sqlite3, sys
db = sqlite3.connect(sys.argv[1])
assert db.execute("PRAGMA integrity_check").fetchone()[0] == "ok"
assert db.execute("SELECT count(*) FROM characters WHERE id=? AND is_player=1", (int(sys.argv[2]),)).fetchone()[0] == 1
' "$RUN/world.db" "$FIRST_CN" || fail "world.db after the crash: not intact or without character $FIRST_CN"
echo "smoke_test: crashed it; restarting from the database"
(cd "$RUN" && MERC_PORT=$PORT exec "$SERVER" serve) > "$RUN/console.log" 2>&1 &
PID=$!
python3 tests/smoke/smoke_client.py "$PORT" 2 | tee "$RUN/client2.log" || fail "client session after the crash failed"
kill -0 "$PID" 2>/dev/null || fail "server died after the crash"
SECOND_CN=$(sed -n 's/.*new login OK - cn=\([0-9]*\).*/\1/p' "$RUN/client2.log")
[ "$SECOND_CN" != "$FIRST_CN" ] || fail "character $FIRST_CN was lost in the crash (its slot was given out again)"
grep -q "the world is the database's last snapshot" "$RUN/console.log" || fail "no 'last snapshot' line after the crash"
kill -INT "$PID"
for _ in $(seq 1 120); do
	kill -0 "$PID" 2>/dev/null || break
	sleep 0.5
done
kill -0 "$PID" 2>/dev/null && fail "server did not shut down within 60s of SIGINT"
set +e; wait "$PID"; STATUS=$?; set -e
PID=

grep -q "AddressSanitizer\|runtime error:" "$RUN/console.log" && fail "sanitizer reported an error"
[ "$STATUS" -eq 0 ] || fail "server exited with status $STATUS"
grep -q "Server down" "$RUN/console.log" || fail "no 'Server down' line in the log"
grep -q "the world saved in world.db" "$RUN/console.log" || fail "no 'world saved' line at the shutdown"

# GF_DIRTY (bit 5 of the global flags) must be cleared in the saved world
python3 -I -c '
import sqlite3, sys
flags = sqlite3.connect(sys.argv[1]).execute("SELECT flags FROM globals WHERE id=1").fetchone()[0]
sys.exit(1 if flags & (1 << 5) else 0)
' "$RUN/world.db" || fail "world.db still marked dirty after the shutdown"

# going back on purpose: the newest checkpoint back as world.db, the live one kept
(cd "$RUN" && "$SERVER" restore --yes) > "$RUN/restore.log" 2>&1 || { cat "$RUN/restore.log" >&2; fail "restore failed"; }
grep -q "Restored ckpt-" "$RUN/restore.log" || fail "restore did not say what it restored"
ls "$RUN"/.checkpoint/replaced-*/world.db >/dev/null 2>&1 || fail "the replaced world.db was not kept"
python3 -I -c '
import sqlite3, sys
assert sqlite3.connect(sys.argv[1]).execute("PRAGMA integrity_check").fetchone()[0] == "ok"
' "$RUN/world.db" || fail "the restored world.db is not intact"

echo "smoke_test: OK - $(basename "$SERVER") served a full login, survived a crash, shut down cleanly and restored a checkpoint"
