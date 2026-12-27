# openMerc server
* Get the repo, then in `Source/Server`:
  * `make deps` installs the packages needed (apt, sudo): compiler, zlib, libcrypt, python3 (builds
    the website), Caddy (serves it, with HTTPS) and gdb for `make check`
  * `make` builds, `make install` deploys to `/home/merc` (sudo): `merc-server`, the systemd service
    `merc`, the website and Caddy in front of it (`deploy/merc.caddy.in`; `SITE_ADDRESS=merc.example.org`
    for HTTPS with an automatic certificate, default `:80`). The world is `world.db` there: an
    existing one is kept, and a new install gets a fresh world made from `content/`; `make install-data` replaces it with a
    fresh one (the old one is kept as `world.db.replaced-<time>`).
* Run it as a service: `sudo systemctl enable --now merc` (starts now and at every boot);
  `merc-server attach` (in `/home/merc`, or with `MERC_DATA_DIR=/home/merc`) gives its console,
  `sudo systemctl stop merc` shuts it down cleanly. After a crash the service starts again from
  the world's last snapshot (see [Running it as a service](#running-it-as-a-service)).
* Or run it in a terminal: `./merc-server serve` in `/home/merc`. The terminal is then a console (type `help`):
  the log goes to `server.log` (shown on the terminal while starting and shutting down; while
  it runs only warnings appear, marked `!`; `log [lines]` / `log follow` show the log);
  `shutdown` or `CTRL + C` stops it.

## The `merc-server` command
`merc-server <command> [options]`; `merc-server help [command]` lists everything.
Every command works on the world in the current directory (the one holding `world.db`),
or `--data-dir DIR`, or `$MERC_DATA_DIR` (so e.g. `export MERC_DATA_DIR=/home/merc` lets you run
`merc-server status` from anywhere).

| Command | What it does |
|---|---|
| `serve` | run the game server in this terminal with a console; the log goes to `server.log` (`--log-file FILE`). `--port N` (default `$MERC_PORT`, else 5555). After a crash it starts from the database's last snapshot (`--allow-dirty` / `--restore-if-dirty` are still accepted and do nothing) |
| `populate`, `remove`, `wipe`, `lights`, `skills` | maintenance jobs (the server must be stopped); `populate`, `remove`, `wipe`, `load-content` and `restore` ask you to type their name first (`--yes` skips that, e.g. in scripts) |
| `status` | is a server running here; its uptime, players, traffic; the newest checkpoint (exit 3 = not running) |
| `stop [now \| <minutes> [reason] \| cancel]` | shut the running server down (`now` waits until it is down) or plan/cancel a shutdown |
| `attach` | the console of the running server, from any shell; `detach` (or Ctrl+D) leaves it running |
| `reset-password <player>` | new login keys for a player (while the server runs, through its console; else in `world.db`) |
| `respawn <number\|name>` | reset an NPC now, or list the NPCs and kinds matching a name |
| `init <dir> [--from DIR]` | create a new world in `<dir>`: `content/` and the sprites' names (`Resources/Sprites`, or `sprites` in `server.conf`) loaded into a new `world.db` and populated (the NPCs appear about ten seconds after the server starts), badnames/badwords and `server.conf` (default source: the source tree next to `merc-server`) |
| `dump-content [dir]`, `load-content [dir]` | the kinds, NPCs, placed items and map as text files (`content/`, committed), and back. `load-content` also works while the server runs: the game stops for about two seconds, NPCs that changed come back after ten, doors and switches are as the files have them, and what players dropped stays. It also tells the world the names of the sprites, which it needs to show an item's wear |
| `migrate` | create `world.db` or bring its schema up to date (`serve` does it too) |
| `api <path>` | print what the web API answers for a path (`status`, `who`, `top`, `char/<n>`, ...) on this world, without a running server |
| `players [text]`, `player <number\|name>` | list the players / print a player's whole record (TOML) |
| `player-set <number>` | change a player: the fields as TOML on stdin (`gold = 100`). Studio's Players workspace uses these three |
| `completion bash` | a bash completion script: `source <(merc-server completion bash)` (`make install` installs it) |
| `restore [list\|<checkpoint>]` | put the newest (or a named) checkpoint back as `world.db` (server stopped; the replaced one is kept); `list` shows them |
| `simulate --ticks N --seed S [--script F] [--capture F] [--world-out DIR]` | the game without network, deterministic (see below) |

The server console (while `serve` runs, in its terminal or through `merc-server attach`;
in an attached console `exit`/`quit`/`detach` leave, `shutdown` stops the server):

| Command | What it does |
|---|---|
| `log [lines]` | the last lines of the log (default 20) |
| `log follow` | show the live log until Enter |
| `who` | connections: name, character number, position, address |
| `stats` | uptime, tick, players online, traffic |
| `say <text>` | announce to everyone online |
| `kick <player>` | log a player out |
| `reset-password <player>` | new login keys |
| `respawn <number\|name>` | reset an NPC / list NPCs and kinds by name |
| `load-content [dir]` | bring the content files into the running world (Studio's *File > Push to server* does it) |
| `info <player\|number>` | a character's details (rank, exp, position, hp, gold, online time, kills) |
| `find <name>` | characters, NPCs and kinds whose name contains it, and where each NPC stands |
| `ban <player\|a.b.c.d>` | ban a player's known networks (and kick them) or an address's class C network |
| `unban <number>`, `bans` | remove a ban / list the bans |
| `config reload` | re-read `server.conf` without a restart |
| `save` | save the world to `world.db` now and take a checkpoint |
| `shutdown [now]` | shut down cleanly now |
| `shutdown <minutes> [reason]` | shut down later, warning the players every minute and at 30 and 10 seconds |
| `shutdown cancel` | cancel a planned shutdown |

On a terminal the console has line editing: the input line (`merc> `) stays at the bottom while
warnings and replies print above it; arrows/Home/End/Ctrl+A/E/U/K/W edit, Up/Down browse the
history (kept in `console_history`), Tab completes commands and, after `info`/`kick`/`ban`/
`reset-password`, player names. Commands that change nothing can be shortened (`st` = `stats`);
the others (`shutdown`, `kick`, `ban`, `say`, ...) must be typed in full. Warnings are yellow
(`NO_COLOR` turns colour off).

Actions are also written to the log. Without a terminal (stdin closed, e.g. under a service
manager) the server runs without the console.

### Running it as a service

`make install` installs the systemd unit `/etc/systemd/system/merc.service` (from `deploy/merc.service.in`,
running as the user who ran `make install`, in `/home/merc`); it does not enable or start it.

| | |
|---|---|
| `sudo systemctl enable --now merc` | start it now and at every boot |
| `systemctl status merc` | is it running, and why it stopped |
| `merc-server attach` | its console (through `server.sock` next to `world.db`, owner only); `detach` leaves it running |
| `merc-server stop [<minutes> [reason]]` | a planned shutdown with warnings to the players (the service then stays stopped) |
| `sudo systemctl stop merc` | shut it down now, cleanly |
| `journalctl -u merc` | what it printed; the full log is `server.log` |

Under the service there is no terminal, so the console is only reachable with `attach`.

**After a crash** systemd starts it again (`Restart=on-failure`). The world is saved to `world.db`
as consistent snapshots (every `snapshot_seconds`, and within a second of a login, logout, trade
or `player-set`), so the restart simply goes on from the last one: at most those seconds are lost,
for everyone at once, and nothing is half-done. If it fails 3 times in 10 minutes systemd gives
up: `systemctl status merc` shows it failed; look at `server.log` (and `merc-server restore list` /
`restore <name>` to go back to a checkpoint on purpose).

Old forms: `./server console` / `./server` → `merc-server serve` (or the `merc` service),
`./start.sh`/`./shutdown.sh` → `systemctl start/stop merc` or `merc-server stop`, `./setup.sh` →
`make deps && make install`, `./server pop|rem|light|skill` → `populate|remove|lights|skills`,
`./password <name>` → `reset-password <name>`, `./respawn <n>` → `respawn <n>`. Gone with the
`.dat` files: `load|save` / `load-chars|save-chars` (the per-player backup; the snapshots and
checkpoints cover it) and `export-dat`.

## Settings
The server reads `server.conf` from its directory (next to `world.db`) at start-up; without
it, defaults are used. `make install` puts a commented `server.conf.example` there and
creates `server.conf` from it if there is none. Currently:
* `export_dir`: where the god command `#save <player>` exports a player's login file
  (`<name>.moa`, the file the client opens with "Load") for account recovery.
  Default `.save`; created if missing.
* `db_file` (`world.db`): the database, relative to the server's directory.
* `web_port` / `web_bind` / `web_root` / `web_timeout_ms` (8080 / `127.0.0.1` / `web` / 3000):
  the web port for the site and the API (0 = off; keep `127.0.0.1` unless the
  proxy is elsewhere), the folder of the built site, and how long an API request may wait for
  the game loop before it gets a 503.
* `snapshot_seconds` (10): how often the world is saved to `world.db` (only what changed, in one
  transaction; a login, logout, trade or `player-set` saves within a second anyway).
* `checkpoint_minutes` / `checkpoint_keep` / `checkpoint_dir` (15 / 4 / `.checkpoint`): backups of
  `world.db` (in the background) to go back to on purpose with `merc-server restore`; a crash
  needs none.
* `console_warnings` (1): while the server runs, show warnings on the console (lines about
  errors, failures, panics, "Server too slow"; at most 10 a minute). Player chat never counts.
* `log_time_format` (`classic`): `iso` writes `2026-11-22 00:02:39` instead of `22.11.26 00:02:39`.
* `log_max_mb` / `log_keep` (50 / 5): the log rotates by size into `server.log.1` ... `.5`
  (0 = never; SIGHUP still reopens the file for an external logrotate).
* `god_password_hash`: hash of the creator password (players who say it become a greater
  god). Make it with `openssl passwd -6`. Empty by default: nobody can. Keep `server.conf`
  private (`chmod 600`).

## Code
The server is C++20 (`g++`). The game works on the world in memory (records laid out as the
compiler does it); it is stored in `world.db` (SQLite), and the world's content (templates, map,
placed items, weather zones, areas, recipes, quests, what the NPCs know) is also kept as text in `content/`, which
`merc-server load-content` and `reload-content` bring into a world and Studio edits. The network
protocol is Protocol Buffers (`Source/Common/proto/merc.proto`); it is no longer the original's,
so only a client built from the same sources connects.

The sources are in `src/`, one folder per part of the program; includes are written from
`src/` (`#include "storage/db/db.h"`):

| Folder | What is in it |
|---|---|
| `src/core/` | the data model: the records (`data.h`, `gendefs.h`), `world.*`, the slot and number names (`char_layout.h`, `effects.h`, `numbers.h`; the item drivers are in `../Common/itemdrivers.h`), `entity.h`, `server.h`, helpers (`helper.*`) |
| `src/game/` | the game rules, in the folders below (no loose files) |
| `src/game/world/` | the map and what happens on it: tiles, areas, placement, what is seen, paths, populating, the tick loop (`tick.cpp`) |
| `src/game/session/` | a player's connection: login, what the client is shown (view sync), messages, bans, name filter |
| `src/game/npc/` | NPC AI: the drivers, the special drivers (Grolmy, Malte, city attack, ...), NPC chat (conversation.cpp), Lab 9 |
| `src/game/items/` | items: what each kind of item does (`kinds/`: the driver table and the kinds, in files by theme) and the other item functions by area |
| `src/game/quests/` | quests: the ones there are (`quest_book`), each player's own (`quest_log`), when one is offered or done (`quest_rules`), the kinds of objectives and rewards (`quest_goals`, `quest_gifts`), things only a player on a quest finds (`quest_items`), what the client is told (`quest_view`) |
| `src/game/skills/` | skills and spells |
| `src/game/commands/` | the `#` commands said in the game, one file per `#help` section, and the parser and help that run them |
| `src/game/characters/` | what a character does, has and shows: actions (`act.cpp`, `do.cpp`), combat, stats, inventory, depot, shops, looks, creation; and the rules that differ between players, companions and NPCs (`character_rules.h`) |
| `src/game/god/` | the work of the god/admin commands |
| `src/net/` | client connections, the listening server, the protocol helpers |
| `src/storage/` | the Storage (load at start-up, save), snapshots, checkpoints, `content/` (TOML) |
| `src/storage/db/` | world.db itself: SQLite wrapper, schema migrations, the record, map, globals and bans tables |
| `src/web/` | the web port and the JSON API |
| `src/app/` | the program: `main`, the command line, the console, settings, logging, the main loop (`game.*`), simulate, start-up |

Beside `src/`: `content/` (the world's content), `data/` (badnames/badwords, copied next to
the server), `deploy/` (`server.conf.example`, the Caddy and systemd templates), `site/` (the
web site) and `tests/`.

`merc-server simulate --ticks N --seed S [--script F] [--capture F] [--world-out DIR]` runs the
game without network, with a fixed random seed, a simulated clock and optional scripted
players (see the top of `src/app/sim.cpp`). The same world, seed and script always give the same
results, which is how each refactoring step is checked against the previous one
(`--world-out` writes the world at the end as raw files, for hashing). Run it on a copy of
the world: it saves to `world.db` like the real server.

## Tests
`make test` builds and runs the unit tests (`tests/`, [doctest](../third_party/doctest/)):
command line, settings, log, checkpoints and restore, the world files, entity handles,
admin/ban/console commands, the line editor, game helpers, and a deterministic simulated
session. Most build a small world of their own; the rest work on temporary copies of the test world
(`make testworld`: the fresh world from `content/` after ten simulated minutes). `make test-asan` runs them under
AddressSanitizer. The client has its own `make test` (Source/Client).

`make check` runs everything to do before a commit, side by side: the unit tests (each case
alone, then in shuffled groups), the web
site, a real login over the network (also under AddressSanitizer), the code style and the
list of what the code may not contain (`tests/bans.toml`). It needs gdb and python3. See
[tests/README.MD](tests/README.MD).

The code style (K&R braces, 4 spaces, 120 columns) is in `Source/.clang-format`. `make format`
formats everything; it uses a pinned clang-format that `Source/tools/clang-format` installs into
`Source/.tools/` the first time (python3-venv, from `make deps`). Editors that format with
clang-format pick up the same file.

## Web site
merc-server serves it on its web port (`web_port` in `server.conf`, default 8080 on
127.0.0.1); Caddy, installed by `make install`, puts it on ports 80/443.
* The public site (`site/`: news, manual, status, who's online, rankings, character pages)
  reads the game's JSON API under `/api/`.
* Old `/cgi-bin/info.cgi?...` addresses redirect to the new pages.

## Credit and licence

The server is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](LICENSE.MD) asks.

# Old README Info:
Please read the LICENSE

There is a bug somewhere if the server finds lost items (garbage collection) or
lost links!

Take great care not to call `act_xxx()` twice from a driver!

`MAXCHARS` may not exceed `0x7fff` since `0x8000` is used as a flag for
`do_look_depot()` in `do.cpp` and `tick.cpp`

usage of data for players:

* `0:`      away from keyboard
* `1-9:`    group with X,Y...
* `10:`     following X
* `11:`     no fightback
* `12:`     follow suspension timeout
* `13:`     money in bank
* `14:`     number of deaths
* `15:`     killed by X
* `16:`      date
* `17:`      area
* `18:`     current experience for pentagramas
* `19:`     lag timer
* `20:`     highest gorge solved
* `21:`     seyan'du sword: bits of shrines already used
* `22:`     current monster in arena
* `23:`     overall kill counter - below own rank
* `24:`     overall kill counter - at own rank
* `25:`     overall kill counter - above own rank
* `26:`     black stronghold kill counter - below own rank
* `27:`     black stronghold kill counter - at own rank
* `28:`     black stronghold kill counter - above own rank
* `29:`     other players killed outside of arena
* `30-39:`  soft ignore list
* `40:`     shopkeepers etc. killed
* `41:`     black stronghold points already spent
* `42:`     group
* `43:`     black candles returned
* `44:`     number of times X was saved by the gods
* `45:`     level X got hp/end/mana bonus for
* `46-49:`  Flags of explorer points we visited (1,2,4,8,16)
* `50-59:`  hard ignore list
* `60-63:`  Flags of killed NPC of certain class
* `64:`     current ghost companion
* `65:`     player #ALLOWed to search corpse
* `66:`     Corpse's owner
* `67:`     Riddle giver (lab 9)
* `68:`     Date of last player attack (CHD_ATTACKTIME)
* `69:`     Last player attacked       (CHD_ATTACKVICT)
* `70:`	number of fire points
* `71:`     number of says/tells/looks/lights
* `72:`     bad word score
* `80-89:`	seen logging in from these class C nets
* `90:`     number in database
* `92:`     reserved
* `96:`     queued spells
* `97:`     computation time used last action
* `98:`     computation time used
* `99:`     used by populate

## Text:
* (`0-2` are clobbered by login)
* `0:`      afk message
* `3:`      mark message
