# Server tests

Run everything before a commit with `make check` (needs gdb and python3):
the unit tests, the three checks below, the golden run and the login test
again with the players in world.db (`--sqlite`, `SMOKE_STORAGE=sqlite`), and
the login test again under AddressSanitizer. It first builds the normal server, the unit tests, the
golden variant and the ASan server in parallel (`-j$(nproc)`), then runs
the ten checks side by side (`make check-unit`, `check-golden`,
`check-golden-sqlite`, `check-layout`, `check-api`, `check-site`, `check-admin`, `check-smoke`, `check-smoke-sqlite`, `check-smoke-asan` run one alone); each
check's output appears in one piece when it is done. The smoke tests use
ports 15555, 15557 (sqlite) and 15556 (ASan).

| What | Run | Checks |
|---|---|---|
| Unit tests (`*.cpp`, doctest) | `make test`, `make test-asan` | the CLI, settings, log, checkpoints, world files, entity handles, console, line editor, game helpers, a simulated session |
| Golden run (`golden/`) | `tests/golden/golden.sh [--twice] [--record] [--sqlite]` | 10 minutes of scripted play (`golden.sim`) on a copy of the repo's world: SHA-256 of every data file and of everything sent to the players must equal `reference.txt`, which was recorded from the original C server. So the game behaves exactly as before. `--sqlite`: the same with `storage = sqlite` (after `import-dat`: players, globals, bans and templates come from world.db); all the same hashes must match (world.db itself is not compared). |
| Layout (`layout/`) | `tests/layout/check_layout.sh [--regen]` | every field offset and size of the on-disk structs against `i386.ref`, the layout of the original 32-bit build (tag `v2-legacy`), so existing `.dat` files and clients keep working |
| Web API (`web/`) | `tests/web/api_reference.sh [merc-server] [--record]` | `merc-server api` on a copy of the repo world must answer every page (status, who, gods, staff, top, xtop/dtop by rank, hog, effects, each listed player, a non-player) as recorded in `api_reference.json`, which was recorded right after the API matched the old info.cgi page by page. Re-record only on a deliberate API or world-data change |
| Web site (`web/`) | `tests/web/site_test.sh [merc-server]` | builds site/ (broken links fail), serves it from a real merc-server: every page and asset, the old info.cgi addresses redirect; with Chrome installed, the live pages (status, rankings, character, who, internals) render filled from the API |
| Admin app (`web/`) | `tests/web/admin_reference.sh [merc-server] [--record]` | on a running merc-server: the lists (six character template lists, item templates, players, items) and item drivers as recorded in `admin_reference.json` (recorded right after they matched the old acct.cgi); an edit reaching the live files and the audit log, the bytes after a string's NUL kept, bad edits refused, copy, delete, the .moa bytes, roles, CSRF |
| Login (`smoke/`) | `tests/smoke/smoke_test.sh [binary] [seconds]` | starts the server on a copy of the world (port `SMOKE_PORT`, default 15555); `smoke_client.py` creates a character over the real protocol, plays, logs out and back in; then a clean shutdown |
| Same code (`same_code.sh`) | `tests/same_code.sh ref`, edit, `tests/same_code.sh check` | for pure renames and cleanups: every object file byte-identical to before (debug info aside) |

## Notes

- **The golden reference belongs to the repo's `.dat` snapshot and to
  `golden.sim`.** After committing new world data, or a deliberate change in
  game behaviour, re-record it: `tests/golden/golden.sh --record`, and say so
  in the commit. Its build uses `-ftrivial-auto-var-init=zero`, a guard
  from when the server sent uninitialised stack bytes in some packets (fixed
  in S6a; the normal build now sends the same bytes).
- `golden.sim`'s re-login uses the keys the server hands out to the first new
  character with seed 1 (Ishgaro, 2430); see the top of `sim.cpp` for the
  script format.
- `check_layout.sh --regen` rebuilds `i386.ref` from the `v2-legacy` tag with
  `gcc -m32` and gdb; only needed if the reference itself is wrong.
