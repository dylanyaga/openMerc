# Server tests

Run everything before a commit with `make check` (needs gdb and python3):
the unit tests, the checks below, and the login test again under
AddressSanitizer. It first builds the normal server, the unit tests, the
golden variant and the ASan server in parallel (`-j$(nproc)`) and the two
test worlds, then runs the ten checks side by side (`make check-unit`,
`check-golden`, `check-layout`, `check-api`, `check-site`, `check-admin`,
`check-smoke`, `check-smoke-asan`, `check-format`, `check-ratchet` run one alone); each check's output appears
in one piece when it is done. The smoke tests use ports 15555 and 15556 (ASan).
About a minute when nothing needs building; after a change to a core header
(every object includes it, three builds) about three and a half.

The build tracks header dependencies (`-MMD -MP`: each object's `.d` file
lists the headers it includes), so a change to a header rebuilds only the
objects that include it.

There are no `.dat` files any more: the tests start from worlds made
from `content/`:
- `make seed` (`.obj/seed/world.db`): `merc-server init`, i.e. `content/`
  loaded into a new world.db and populated (every NPC template gets its
  respawn timer, so the NPCs appear ten seconds into the run). The golden run
  and the smoke tests start from it.
- `make testworld` (`.obj/testworld/world.db`): the seed after the golden
  script's ten game minutes (the NPCs up, two players: Dorun 1, Litan 1344).
  The unit tests (`OpenWorld`, `copy_world`) and the web tests start from it.
  `OpenWorld` zeroes every character's sent-byte counters (`comp_volume`,
  `raw_volume`) when it loads it: they grow with any text the golden script
  makes the server send, and would change every test that folds whole
  character records.

| What | Run | Checks |
|---|---|---|
| Unit tests (`*.cpp`, doctest) | `make test` (every test case in its own process, side by side: `tests/run_unit.py`, ~35 s instead of ~2 min; so every case must pass alone), `make test-serial [ARGS=...]` (one process, file order; `ARGS=--order-by=rand --rand-seed=N` for another order), `make test-asan`. Every case starts from the state of a fresh process (testutil.cpp's FreshState listener: a new Game and App, no world open, the real clock, random() unseeded), so a case passes the same alone, in file order and in any order; `make check-unit` checks it after running the cases alone (not beside them: memory): the cases shuffled into 12 groups, each group in one process in a random order (`tests/run_unit.py --groups 12 [--seed S]`; the seed is printed, a failure names it and the group's order) | the CLI, settings, log, checkpoints, the World and world.db, import-dat, content files, entity handles, console, line editor, game helpers, a simulated session |
| Golden runs (`golden/`) | `tests/golden/golden.sh [--twice] [--record] [--only NAME]` | scripted play on a copy of the fresh world (`.obj/seed`), two scenarios: `golden.sim` (10 minutes: logins, walking, talking) and `golden2.sim` (a god running the god commands, creating, using and combining one item of every kind, visiting one placed item of every kind, casting every spell; a player shopping, using the bank, dying, logging out in the tavern and back in). SHA-256 of the world at the end (`simulate --world-out`: every table in the original record layout) and of everything sent to the players must equal `reference.txt` / `reference2.txt`. So the game behaves exactly as before. Also prints the simulated ticks per second. |
| Golden bisect | `tests/golden/bisect.sh [--only NAME] OLD [NEW]` | when a golden run differs: runs two builds (binaries or git commits) with `simulate --hashes` and names the first tick and the tables (or the output) that differ |
| Coverage | `make coverage` (`tests/coverage.sh`) | builds with `--coverage`, runs the golden scenarios, then the unit tests; `.obj/coverage/report.txt` (lines per file, golden alone and with the unit tests) and `unrun.txt` (the game functions nothing runs). The golden runs only prove "no change" for the code they reach: look here before converting code |
| Ratchet (`oo_ratchet.sh`) | `tests/oo_ratchet.sh [--update\|--summary]` | the move to classes: per file the raw record accesses (`world.chars[` ...), `player[`, `(int cn` parameters and non-const globals must not rise above `oo_ratchet.txt`; when they fall, `--update` locks the new numbers in (the check fails until then) |
| Layout (`layout/`) | `tests/layout/check_layout.sh [--regen]` | every field offset and size of the records against `i386.ref`, the layout of the original 32-bit build (tag `v2-legacy`): import-dat reads old `.dat` files in it, and the database's field tables and the clients rely on it |
| Web API (`web/`) | `tests/web/api_reference.sh [merc-server] [--record]` | `merc-server api` on a copy of the test world must answer every page (status, who, gods, staff, top, xtop/dtop by rank, hog, effects, each listed player, a non-player) as recorded in `api_reference.json`. Re-record only on a deliberate API or world-data change |
| Web site (`web/`) | `tests/web/site_test.sh [merc-server]` | builds site/ (broken links fail), serves it from a real merc-server: every page and asset, the old info.cgi addresses redirect; with Chrome installed, the live pages (status, rankings, character, who, internals) render filled from the API |
| Admin app (`web/`) | `tests/web/admin_reference.sh [merc-server] [--record]` | on a running merc-server: the lists (six character template lists, item templates, players, items) and item drivers as recorded in `admin_reference.json` ; an edit reaching world.db (within a second) and the audit log, the bytes after a string's NUL kept, bad edits refused, copy, delete, the .moa bytes, roles, CSRF |
| Login (`smoke/`) | `tests/smoke/smoke_test.sh [binary] [seconds]` | starts the server on a copy of the fresh world (port `SMOKE_PORT`, default 15555); `smoke_client.py` creates a character over the real protocol, reads a fixed number of tick frames (seconds x 18: a count, not a rate, so a slow ASan build under load passes; a 120 s timeout catches a hung server), logs out and back in; then SIGKILL: world.db must be intact with the character, and the restart goes on from it; then a clean shutdown (GF_DIRTY cleared in world.db) and a `restore` of the newest checkpoint |
| Code style (`check-format`) | `make check-format`; `make format` fixes it | every file in src/ and tests/ formatted by the pinned clang-format (`../tools/clang-format`, style `../.clang-format`) |
| Same code (`same_code.sh`) | `tests/same_code.sh ref`, edit, `tests/same_code.sh check` | for pure renames and cleanups: every object file byte-identical to before (debug info aside) |
| Mutation check (`mutate.py`) | `tests/mutate.py --tc 'characterize: x*' [--function F] [--per-function N] [--sample N] [--only ids] [--results f.json] FILE...` | does a characterisation test notice changes? Mutates the code under test one small change at a time (comparisons, `&&`/`\|\|`, `+=`/`-=`, return values, numbers) and runs the tests on each mutant; prints the counts and every MISSED mutant (a gap in the test, or equivalent). Not in `make check`. Fast: -O1, `--abort-after=1` (check each digest as soon as the test has it), 4 git worktrees in parallel under `$TMPDIR` (~0.4 GB each), set up from HEAD plus the uncommitted changes and removed at the end. A thin wrapper around the shared `Source/tools/mutate.py --program server` (the client uses the same tool) |
| Deep check (`make check-deep`, not in `make check`) | `make check-deep [FUZZ_DEEP=120]` before a push or a milestone (about 9 minutes, plus a first build of the san and fuzz variants) | the san build (ASan + UBSan with bounds and alignment + the checked build) over both golden runs and every unit test, with `halt_on_error=1`: the first sanitizer report fails the run (a report inside a test that captures stderr shows only as a silent exit 1: rerun that case under gdb with `catch syscall exit_group`); then `tests/fuzz/check_fuzz.sh`: FUZZ_DEEP seconds of each fuzz target on its corpus, failing on any new crash file |
| Fuzzing (`fuzz/`, not in `make check`) | `make fuzz [FUZZ_TARGET=client\|login] [FUZZ_TIME=600] [FUZZ_JOBS=8]`; `make fuzz-bin` builds both; from `.obj/fuzz`, `./fuzz_<target> FILE` replays one input with file and line | libFuzzer over what clients send, the server's objects built with clang, ASan + UBSan + the checked build into `.obj/fuzz` (needs clang). Shared set-up in `fuzz_world.h`: the test world loaded once, every record array put back before each input, a socketpair connection. An input is one set-up byte, then 16-byte packets. **client** (`fuzz_client.cpp`): Litan logged in; the byte picks his role (player, god, builder, staff, shut up, dying); each packet through the command parser, then his part of two ticks; one world tick at the end. **login** (`fuzz_login.cpp`): a fresh connection; the byte turns on the player cap and a ban of its address; each packet through the command parser and the login state machine; a challenge answer of 0 and a login with both passwords 0 are filled in with the right values, so creation and log-in (of any character number) are reached. Seeds: `make_seeds.py`; corpus and crashes in `.obj/fuzz/<target>/`. The run doesn't symbolize reports (a job symbolizing under load deadlocked in the hang alarm), so replay a crash alone to see where. ~20-30 inputs/s per process (each restores ~140 MB of records) |
| Memory safety (not in `make check`) | `make san-bin` + `GOLDEN_BIN=.obj/san/merc-server tests/golden/golden.sh`; `make test-san` (or `tests/run_unit.py -j 6 .obj/san/tests/run-tests`); `make pattern-bin` + `GOLDEN_BIN=.obj/pattern/merc-server tests/golden/golden.sh` | san: AddressSanitizer + UndefinedBehaviorSanitizer (alignment included) with `bounds-strict` (array indexes inside records) + `-DMERC_CHECKED` (`Records<T>::operator[]`, which every handle uses, and `Tile::at()` stop at an index outside the array or the map: all records of a kind are one allocation, which ASan alone can't see into); UBSan reports and goes on: `UBSAN_OPTIONS=log_path=DIR/r` collects them (tests that capture stderr swallow them otherwise; gdb `catch syscall exit_group` finds a silent exit). pattern: uninitialised locals filled with a pattern instead of zeros; a golden hash that differs from the reference = such a local reaches the world or a client. Change a flag: delete its `.obj/san` (objects don't rebuild on flag changes). valgrind (`--track-origins=yes`) over `simulate` finds uninitialised heap reads (~100x slower) |

## Notes

- **The golden references belong to `content/` and to the scripts.** After
  changing the content, or a deliberate change in game behaviour, re-record
  them: `tests/golden/golden.sh --record`, and say so in the commit (and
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
- `golden2.sim` is generated: `tests/golden/make_golden2.sh` (the script is
  `make_golden2.py`; it takes the item templates, placed items and map from
  the fresh world and the NPC numbers from a short probe run). Regenerate it
  rather than editing it, then record its reference. It runs with
  `golden2.conf` as server.conf (the god's creator password); a scenario
  file may give its length with a `# golden-ticks N` line.
- `python3 tests/golden/capture_text.py capture.bin` prints what the scripted
  players were told (the text lines per slot and frame): to write a script,
  or to see how two runs' output differs (`KEEP_RUNDIR=1 golden.sh` keeps
  the capture).
- `check_layout.sh --regen` rebuilds `i386.ref` from the `v2-legacy` tag with
  `gcc -m32` and gdb; only needed if the reference itself is wrong.
