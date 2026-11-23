# Server tests

Run everything before a commit with `make check` (needs gdb and python3):
the unit tests, the checks below, and the login test again under
AddressSanitizer. It first builds the normal server, the unit tests, the
golden variant and the ASan server in parallel (`-j$(nproc)`) and the two
test worlds, then runs the nine checks side by side (`make check-unit`,
`check-golden`, `check-layout`, `check-api`, `check-site`, `check-admin`,
`check-smoke`, `check-smoke-asan`, `check-format` run one alone); each check's output appears
in one piece when it is done. The smoke tests use ports 15555 and 15556 (ASan).

There are no `.dat` files any more: the tests start from worlds made
from `content/`:
- `make seed` (`.obj/seed/world.db`): `merc-server init`, i.e. `content/`
  loaded into a new world.db and populated (every NPC template gets its
  respawn timer, so the NPCs appear ten seconds into the run). The golden run
  and the smoke tests start from it.
- `make testworld` (`.obj/testworld/world.db`): the seed after the golden
  script's ten game minutes (the NPCs up, two players: Dorun 1, Litan 1344).
  The unit tests (`OpenWorld`, `copy_world`) and the web tests start from it.

| What | Run | Checks |
|---|---|---|
| Unit tests (`*.cpp`, doctest) | `make test`, `make test-asan` | the CLI, settings, log, checkpoints, the World and world.db, import-dat, content files, entity handles, console, line editor, game helpers, a simulated session |
| Golden run (`golden/`) | `tests/golden/golden.sh [--twice] [--record]` | 10 minutes of scripted play (`golden.sim`) on a copy of the fresh world (`.obj/seed`): SHA-256 of the world at the end (`simulate --world-out`: every table in the original record layout) and of everything sent to the players must equal `reference.txt`. So the game behaves exactly as before. |
| Layout (`layout/`) | `tests/layout/check_layout.sh [--regen]` | every field offset and size of the records against `i386.ref`, the layout of the original 32-bit build (tag `v2-legacy`): import-dat reads old `.dat` files in it, and the database's field tables and the clients rely on it |
| Web API (`web/`) | `tests/web/api_reference.sh [merc-server] [--record]` | `merc-server api` on a copy of the test world must answer every page (status, who, gods, staff, top, xtop/dtop by rank, hog, effects, each listed player, a non-player) as recorded in `api_reference.json`. Re-record only on a deliberate API or world-data change |
| Web site (`web/`) | `tests/web/site_test.sh [merc-server]` | builds site/ (broken links fail), serves it from a real merc-server: every page and asset, the old info.cgi addresses redirect; with Chrome installed, the live pages (status, rankings, character, who, internals) render filled from the API |
| Admin app (`web/`) | `tests/web/admin_reference.sh [merc-server] [--record]` | on a running merc-server: the lists (six character template lists, item templates, players, items) and item drivers as recorded in `admin_reference.json` ; an edit reaching world.db (within a second) and the audit log, the bytes after a string's NUL kept, bad edits refused, copy, delete, the .moa bytes, roles, CSRF |
| Login (`smoke/`) | `tests/smoke/smoke_test.sh [binary] [seconds]` | starts the server on a copy of the fresh world (port `SMOKE_PORT`, default 15555); `smoke_client.py` creates a character over the real protocol, plays, logs out and back in; then SIGKILL: world.db must be intact with the character, and the restart goes on from it; then a clean shutdown (GF_DIRTY cleared in world.db) and a `restore` of the newest checkpoint |
| Code style (`check-format`) | `make check-format`; `make format` fixes it | every file in src/ and tests/ formatted by the pinned clang-format (`../tools/clang-format`, style `../.clang-format`) |
| Same code (`same_code.sh`) | `tests/same_code.sh ref`, edit, `tests/same_code.sh check` | for pure renames and cleanups: every object file byte-identical to before (debug info aside) |

## Notes

- **The golden reference belongs to `content/` and to `golden.sim`.** After
  changing the content, or a deliberate change in game behaviour, re-record
  it: `tests/golden/golden.sh --record`, and say so in the commit (and
  re-record the web references: `api_reference.sh`/`admin_reference.sh
  --record`). Its build uses `-ftrivial-auto-var-init=zero`, a guard from
  when the server sent uninitialised stack bytes in some packets (fixed
  since; the normal build now sends the same bytes).
- History: the reference was recorded from the original C server on the old
  `.dat` world (`c8ba2532`) and held through the whole server redesign and
  the move to world.db; when the `.dat` files went the in-memory server was shown to give exactly
  those hashes on the old world (brought in with import-dat), and then the
  reference was recorded once more on the fresh world from `content/`. The
  web references were first checked against the old CGIs themselves
  (`6c445019`, `368cdc0c`).
- `golden.sim`'s re-login uses the keys the server hands out to the first new
  character with seed 1 in the fresh world (Dorun, 1); see the top of
  `src/app/sim.cpp` for the script format.
- `check_layout.sh --regen` rebuilds `i386.ref` from the `v2-legacy` tag with
  `gcc -m32` and gdb; only needed if the reference itself is wrong.
