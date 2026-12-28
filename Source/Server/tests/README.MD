# Server tests

Run everything before a commit with `make check` (needs gdb and python3):
the unit tests, the checks below, and the login test again under
AddressSanitizer. It first builds the normal server, the unit tests, the
ASan server in parallel (`-j$(nproc)`) and the
test worlds, then runs the checks side by side (`make check-unit`,
`check-site`,
`check-smoke`, `check-smoke-asan`, `check-format`, `check-headers`, `check-proto`, `check-bans`, `check-shake` run one alone; the shake waits for
the unit tests); each check's output appears
in one piece when it is done. The smoke tests use ports 15555 and 15556 (ASan).
Just under a minute when nothing needs building; after a change to a core
header (every object includes it, three builds) some minutes.

The build tracks header dependencies (`-MMD -MP`: each object's `.d` file
lists the headers it includes), so a change to a header rebuilds only the
objects that include it. The tests' own code is compiled without optimization
(a changed test file is ready in 4 seconds instead of 19); the server's code in
the test program is the optimized code of `merc-server`.

There are no `.dat` files any more: the tests start from worlds made
from `content/`:
- `make seed` (`.obj/seed/world.db`): `merc-server init`, i.e. `content/`
  loaded into a new world.db and populated (every NPC gets its
  respawn timer, so the NPCs appear ten seconds into the run). The smoke tests
  start from it.
- `make testworld` (`.obj/testworld/world.db`): the seed after the test world
  script's (`tests/world/testworld.sim`) ten game minutes (the NPCs up, two players, whose names and numbers come out of the simulation: no test may name them).
  The unit tests (`OpenWorld`, `copy_world`) and the web tests start from it.
  `OpenWorld` zeroes every character's sent-byte counters (`comp_volume`,
  `raw_volume`) when it loads it: they grow with any text the script
  makes the server send, and would differ in every comparison of whole
  character records.

Tests do not depend on what `content/` holds (a map paint, a kind's
values, a zone, where a character stands):
- A test of a mechanism starts from `BlankWorld` (`tests/fixture.h`): plain
  ground with nothing on it, and `make_player`, `make_npc`, `make_item`,
  `define_item_template`/`define_char_template` (where the code under test
  makes something by its number), `tick()` and `told()` build what it needs.
  It asserts named results, not a hash of records or of a whole run.
- What makes such a test worth having: every check can fail (`told()` and
  `messages()` empty the list, so read them once; count the messages a loop
  checks; listen at the character who should be told), the case checks all its
  name says, a refusal is shown beside the same set-up working, and a chance is
  checked for each roll of the die (`next_roll(n)`: the next `RANDOM(20)` is n),
  not as a rate over many rounds.
- Only the tests of the `content` suite (`TEST_SUITE_BEGIN("content")`) read
  the shipped world; they check invariants over it (every zone loads, every
  painted tile has its zone), never counts or ids.
- `tests/content_shake.py` (`make check-shake`; in `make check` after the unit tests): copies
  `content/`, makes harmless edits (rewords descriptions, changes values,
  moves items, adds a zone with a painted patch and two kinds), builds a
  world from the copy (`.obj/shake`, made again when `content/` or the server changes) and runs the unit tests outside the content suite on it
  (`MERC_TEST_WORLD`), shuffled into 12 groups with one process each. A test
  that fails there leans on content, or on the tests before it; the command it
  prints runs the same order on the ordinary world, which tells which.
- A test that needs a new, empty database opens it with `open_new_db` or
  `TestDb` (`tests/new_db.h`): it is copied from one migrated once, so it does
  not run every migration again. The tests of the migrations run the real ones.
- A test of loading content files builds a small world of its own
  (`SmallWorld`, `test_content.cpp`): the shipped content is 15,000 files, a
  second for each load.
- What a test costs: a case on `BlankWorld` 0.02 s, one on `OpenWorld` 0.6 s,
  a load of the shipped content 1.2 s. Do not make a world for each row of a
  table when one will do, and go over the dice, not over many seeds.
- Player `#` commands are tested by typing them: `tests/command_speaker.h`
  (`Speaker`: a player on the blank world who `say`s a line and returns what he
  was told) and `test_commands_*.cpp`.
- What a playing client asks for is tested by sending its messages:
  `tests/client_player.h` (`ClientPlayer`: a player whose connection is in the
  game; `send(ask_move(x, y))` returns what he was told, `answers()` every
  message he was sent) and `test_client_commands.cpp`.
- What NPCs answer, riddles and switch notes are tested with the few in
  `tests/knowledge_fixture.h` (`game().knowledge = a_little_knowledge()`),
  not with the shipped ones.
- Skills and spells are tested by using them: `tests/spellcaster.h`
  (`SpellWorld`: the blank world lit and able to make spell items; `Mage`: a
  player who `cast`s with the focus roll the test chose, `next_roll`; the
  pictures, sounds and spells a cast leaves), `test_spells*.cpp` and
  `test_skills.cpp`.
- `tests/bans.toml` says what the code and the tests may not contain (a hash of what happened, a player of the
  shipped world, a raw record access ...), what to use instead, and which few places are left; `make check-bans`.
  `../tools/bans.toml` has what no program's code may contain (`goto`, a sprite by its number).

| What | Run | Checks |
|---|---|---|
| Unit tests (`*.cpp`, doctest) | `make test` (every test case in its own process, side by side: `tests/run_unit.py`, ~30 s instead of ~2 min; so every case must pass alone), `make test-serial [ARGS=...]` (one process, file order; `ARGS=--order-by=rand --rand-seed=N` for another order), `make test-asan`. Every case starts from the state of a fresh process (testutil.cpp's FreshState listener: a new Game and App, no world open, the real clock, random() unseeded), so a case passes the same alone, in file order and in any order; `make check-shake` checks it: the cases shuffled into 12 groups, each group in one process in a random order (`tests/run_unit.py --groups 12 [--seed S]`; the seed is printed, a failure names it and the group's order) | the CLI, settings, log, checkpoints, the World and world.db, content files, entity handles, console, line editor, game helpers, a simulated session |
| Random play (`test_random_play.cpp`, `test_random_world.cpp`, `random_play.h`, `world_rules.h`) | in `make check` a dozen games with fixed seeds; `make play [FIRST=seed] [GAMES=100] [ACTIONS=150]` new ones of all three kinds (`KIND="random play in*"` for some, `PLAY_SHOW=1` to see every action and log line); `make test-deep` 30 new seeds in the san build | players do whatever comes into their heads: on a blank world they move things about, in the shipped one nine of all races use, fight, cast, talk, trade and die, and in the third kind one of them is a god who tries the commands (these two depend on the content, so not in `make check`). After every tick the rules of `world_rules.h` must hold: each thing is in one place and says so itself, tiles and characters agree, values are what working them out again gives, nothing and no gold is lost or made, the server had nothing to repair (its log lines). A game comes from its seed alone. One that breaks a rule is played again with fewer and fewer actions, and only those that matter are printed. `test_world_rules.cpp` breaks each rule by hand; `tick()` of `fixture.h` looks at them too, so every unit test that ticks does. New sorts of actions: `idea()` and `do_it()`; count in the log how often one succeeds, most first tries do nothing. The same for new code: does a game get there at all? A player only ran out of room for a grave once the blank world had its crypt. Two hundred long games: `KIND='random play: things*' tests/random_play.sh RUN-TESTS 200 1200 SEED 4` (50 minutes) and, beside it, `KIND='random play in*' ... 200 430 SEED 6` (65), with a copy of `.obj/tests/run-tests` |
| Coverage | `make coverage` (`tests/coverage.sh`) | builds with `--coverage` and runs the unit tests; `.obj/coverage/report.txt` (lines per file) and `unrun.txt` (the game functions nothing runs): look here before changing code |
| Bans (`bans.toml`) | `make check-bans` | none of the patterns of `../tools/bans.toml` and `tests/bans.toml` appears more often than it allows: raw record accesses, magic numbers, a rule written by hand that has a helper; `../tools/bans.py` reads it |
| Web site (`web/`) | `tests/web/site_test.sh [merc-server]` | builds site/ (broken links fail), serves it from a real merc-server: every page and asset, the old info.cgi addresses redirect; with Chrome installed, the live pages (status, rankings, character, who, internals) render filled from the API |
| Login (`smoke/`) | `tests/smoke/smoke_test.sh [binary] [seconds]` | starts the server on a copy of the fresh world (port `SMOKE_PORT`, default 15555); `smoke_client.py` creates a character over the real protocol, reads a fixed number of tick frames (seconds x 18: a count, not a rate, so a slow ASan build under load passes; a 120 s timeout catches a hung server), logs out and back in; then SIGKILL: world.db must be intact with the character, and the restart goes on from it; then a clean shutdown (GF_DIRTY cleared in world.db) and a `restore` of the newest checkpoint |
| Code style (`check-format`) | `make check-format`; `make format` fixes it | every file in src/ and tests/ formatted by the pinned clang-format (`../tools/clang-format`, style `../.clang-format`) |
| Mutation check (`mutate.py`) | `../tools/mutate.py --program server --tc '#afk*' [--function F] [--per-function N] [--sample N] [--only ids] [--results f.json] FILE...` | do the tests notice changes? Mutates the code under test one small change at a time (comparisons, `&&`/`\|\|`, `+=`/`-=`, return values, numbers) and runs the tests on each mutant; prints the counts and every MISSED mutant (a gap in the test, or equivalent). Not in `make check`. Fast: -O1, `--abort-after=1` , 4 git worktrees in parallel under `$TMPDIR` (~0.4 GB each), set up from HEAD plus the uncommitted changes and removed at the end. One tool for all four programs |
| Statements no test misses (`remove_statements.py`) | `../tools/remove_statements.py --program server --since COMMIT [FILE or FOLDER...]`, or without `--since` for all statements of the files; `--only file:line,...` again for the ones it named; `--list`, `--results f.json` | takes out whole statements (a call, an assignment, `++`), one at a time, and runs the cases that reach each: MISSED = it does something nobody checks, or nothing at all (a counter, a log line, a value the next line sets again); `not run` = no test reaches it. For after a change to many places: the lines that differ from COMMIT, uncommitted ones too. One build with a switch round every statement, so 2,000 statements take a few minutes. Not in `make check`; nothing big beside it. One tool for all four programs |
| Deep check (`make test-deep`, not in `make check`) | `make test-deep [FUZZ_DEEP=120]` before a push or a milestone (12 to 25 minutes; up to half an hour when the san and fuzz variants must be built anew, as after a change of a much-used header) | the san build (ASan + UBSan with bounds and alignment + the checked build) over every unit test, with `halt_on_error=1`: the first sanitizer report fails the run (a report inside a test that captures stderr shows only as a silent exit 1: rerun that case under gdb with `catch syscall exit_group`); then random play with 30 new seeds of each kind; then `tests/fuzz/check_fuzz.sh`: FUZZ_DEEP seconds of each fuzz target on its corpus, failing on any new crash file |
| Fuzzing (`fuzz/`, not in `make check`) | `make fuzz [FUZZ_TARGET=client\|login] [FUZZ_TIME=600] [FUZZ_JOBS=8]`; `make fuzz-bin` builds both; from `.obj/fuzz`, `./fuzz_<target> FILE` replays one input with file and line | libFuzzer over what clients send, the server's objects built with clang, ASan + UBSan + the checked build into `.obj/fuzz` (needs clang). Shared set-up in `fuzz_world.h`: the test world loaded once, every record array put back before each input, a socketpair connection. An input is one set-up byte, then messages (a length byte and an encoded Envelope each). **client** (`fuzz_client.cpp`): a player logged in; the byte picks his role (player, god, builder, staff, shut up, dying); each message through the command parser, then his part of two ticks; one world tick at the end. **login** (`fuzz_login.cpp`): a fresh connection; the byte turns on the player cap and a ban of its address; each message through the command parser and the login state machine; a challenge answer of 0 and a login with both passwords 0 are filled in with the right values, so creation and log-in (of any character number) are reached. Seeds: `make_seeds.py`; corpus and crashes in `.obj/fuzz/<target>/`. The run doesn't symbolize reports (a job symbolizing under load deadlocked in the hang alarm), so replay a crash alone to see where. ~20-30 inputs/s per process (each restores ~140 MB of records) |
| Memory safety (not in `make check`) | `make san-bin`; `make test-san` (or `tests/run_unit.py -j 6 .obj/san/tests/run-tests`) | san: AddressSanitizer + UndefinedBehaviorSanitizer (alignment included) with `bounds-strict` (array indexes inside records) + `-DMERC_CHECKED` (`Records<T>::operator[]`, which every handle uses, and `Tile::at()` stop at an index outside the array or the map: all records of a kind are one allocation, which ASan alone can't see into); UBSan reports and goes on: `UBSAN_OPTIONS=log_path=DIR/r` collects them (tests that capture stderr swallow them otherwise; gdb `catch syscall exit_group` finds a silent exit). After changing a flag delete `.obj/san` (objects don't rebuild on flag changes). valgrind (`--track-origins=yes`) over `simulate` finds uninitialised heap reads (~100x slower) |

## Notes

- The server's golden runs (recorded hashes of the world and of everything
  sent to the players, proving the original's behaviour) were removed on
  2026-12-12 when backwards compatibility was dropped; `git log` before that
  date has them. The pinned hashes of what the rules did, which came after
  them, were replaced by named tests on a blank world until 2026-12-22.
- `tests/world/testworld.sim` builds the test world (`make testworld`). Its
  re-login uses the keys the server hands out to the first new character with
  seed 1 in the fresh world; see the top of `src/app/sim.cpp` for
  the script format.
