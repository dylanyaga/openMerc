#!/bin/bash
# End-to-end smoke test: run a server binary against a throwaway copy of the
# repo's .dat world, log in with tests/smoke/smoke_client.py over the real protocol,
# crash it (SIGKILL), check that serve refuses the unclean world and that
# serve --restore-if-dirty (what the systemd service runs) restores the newest
# checkpoint and serves again, then shut down with SIGINT and check the
# shutdown was clean.
#
#   tests/smoke/smoke_test.sh [server-binary] [seconds-of-ticks]
#
# Environment: SMOKE_PORT (default 15555), KEEP_RUNDIR=1 to keep the run dir,
# SMOKE_STORAGE=sqlite: the world in world.db (import-dat first); after the
# crash the database must be intact and hold the character made before it,
# serve must start from it without a restore (the next new character gets
# another slot), and the shutdown must save the world.

set -euo pipefail
cd "$(dirname "$0")/../.."

SERVER=$(realpath "${1:-./merc-server}")
SECONDS_OF_TICKS=${2:-5}
PORT=${SMOKE_PORT:-15555}
STORAGE=${SMOKE_STORAGE:-dat}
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

mkdir -p "$RUN/.dat" "$RUN/.save" "$RUN/.tmp"
cp --reflink=auto .dat/*.dat "$RUN/.dat/"
cp badnames.txt badwords.txt "$RUN/"
echo "web_port = 0" > "$RUN/server.conf"    # several smoke tests run at once
if [ "$STORAGE" = sqlite ]; then
	(cd "$RUN" && "$SERVER" import-dat --yes) > "$RUN/import.log" 2>&1 || { cat "$RUN/import.log" >&2; fail "import-dat failed"; }
	echo "storage = sqlite" >> "$RUN/server.conf"
fi

echo "smoke_test: starting $(basename "$SERVER") ($STORAGE) on port $PORT in $RUN"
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

if [ "$STORAGE" = sqlite ]; then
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
else
	set +e; (cd "$RUN" && MERC_PORT=$PORT "$SERVER" serve) > "$RUN/refused.log" 2>&1 < /dev/null; STATUS=$?; set -e
	[ "$STATUS" -eq 1 ] || fail "serve on a crashed world exited $STATUS, not 1 (refuse)"
	grep -q "merc-server restore" "$RUN/refused.log" || fail "the refusal does not offer merc-server restore"

	echo "smoke_test: crashed it; restarting with --restore-if-dirty"
	(cd "$RUN" && MERC_PORT=$PORT exec "$SERVER" serve --restore-if-dirty) > "$RUN/console.log" 2>&1 &
	PID=$!
	python3 tests/smoke/smoke_client.py "$PORT" 2 || fail "client session after the restore failed"
	kill -0 "$PID" 2>/dev/null || fail "server died after the restore"
	grep -q "restored checkpoint $(basename "$CKPTS")" "$RUN/console.log" || fail "no 'restored checkpoint' line"
	ls -d "$RUN"/.checkpoint/replaced-* >/dev/null 2>&1 || fail "the replaced files were not kept"
	[ "$(ls -d "$RUN"/.checkpoint/ckpt-*)" = "$CKPTS" ] || fail "the restart added a checkpoint (would push out older ones)"
fi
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
if [ "$STORAGE" = sqlite ]; then
	grep -q "the world saved in world.db" "$RUN/console.log" || fail "no 'world saved' line at the shutdown"
fi

# GF_DIRTY (bit 5 of globs->flags) must be cleared by unload()
FLAGS_OFF=$(awk '$1=="global" && $2=="flags" {print $3}' tests/layout/i386.ref)
python3 - "$RUN/.dat/global.dat" "$FLAGS_OFF" <<'EOF' || fail "global.dat still marked dirty after shutdown"
import struct, sys
data = open(sys.argv[1], "rb").read()
flags, = struct.unpack_from("<i", data, int(sys.argv[2]))
sys.exit(1 if flags & (1 << 5) else 0)
EOF

for f in .dat/*.dat; do
	[ "$(stat -c %s "$f")" = "$(stat -c %s "$RUN/$f")" ] || fail "$f changed size during the run"
done

echo "smoke_test: OK - $(basename "$SERVER") ($STORAGE) served a full login and shut down cleanly"
