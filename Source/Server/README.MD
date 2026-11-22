# openMerc server
* Get the Repo
* Run `chmod +x setup.sh`
* Run `./setup.sh`
* Change directories to `/home/merc/`
* Run the server with: `./merc-server serve`. It runs in the terminal as a console (type `help`):
  the log goes to `server.log` (shown on the terminal while starting and shutting down; while
  it runs only warnings appear, marked `!`; `log [lines]` / `log follow` show the log);
  `shutdown` or `CTRL + C` stops it.
  `./start.sh` runs it in a tmux session called `merc` (`tmux attach -t merc`), `./shutdown.sh` stops it.
* After further changes, run `make` to build and `make install` to deploy (existing world data is kept; `make install-data` replaces it)

## The `merc-server` command
`merc-server <command> [options]`; `merc-server help [command]` lists everything.
Every command works on the world in the current directory (the one holding `.dat/`),
or `--data-dir DIR`, or `$MERC_DATA_DIR` (so e.g. `export MERC_DATA_DIR=/home/merc` lets you run
`merc-server status` from anywhere).

| Command | What it does |
|---|---|
| `serve` | run the game server in this terminal with a console; the log goes to `server.log` (`--log-file FILE`). `--port N` (default `$MERC_PORT`, else 5555), `--allow-dirty` to start after a crash |
| `populate`, `remove`, `wipe`, `lights`, `skills`, `load-chars`, `save-chars` | maintenance jobs (the server must be stopped); `populate`, `remove`, `wipe`, `load-chars` and `restore` ask you to type their name first (`--yes` skips that, e.g. in scripts) |
| `status` | is a server running here; its uptime, players, traffic; the newest checkpoint (exit 3 = not running) |
| `stop [now \| <minutes> [reason] \| cancel]` | shut the running server down (`now` waits until it is down) or plan/cancel a shutdown |
| `attach` | the console of the running server, from any shell; `detach` (or Ctrl+D) leaves it running |
| `reset-password <player>` | new login keys for a player (works while the server runs) |
| `respawn <number\|name>` | reset an NPC template now, or list templates matching a name |
| `init <dir> [--from DIR]` | create a new world in `<dir>`: the `.dat` snapshot, badnames/badwords and `server.conf` (default source: next to `merc-server`) |
| `completion bash` | a bash completion script: `source <(merc-server completion bash)` (`make install` installs it) |
| `restore [list\|<checkpoint>]` | put the newest (or a named) checkpoint back after a crash (server stopped); `list` shows them |
| `simulate --ticks N --seed S [--script F] [--capture F]` | the game without network, deterministic (see below) |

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
| `respawn <number\|name>` | reset an NPC template / list templates |
| `info <player\|number>` | a character's details (rank, exp, position, hp, gold, online time, kills) |
| `find <name>` | characters and templates whose name contains it |
| `ban <player\|a.b.c.d>` | ban a player's known networks (and kick them) or an address's class C network |
| `unban <number>`, `bans` | remove a ban / list the bans |
| `config reload` | re-read `server.conf` without a restart |
| `save` | write the data files to disk now and take a checkpoint |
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

`serve` stays in the foreground, so a service manager can run it directly; the console is then
reachable with `merc-server attach` (through `server.sock` next to `.dat/`, owner only). Example
systemd unit (`/etc/systemd/system/merc.service`):

```
[Unit]
Description=Mercenaries of Astonia server
After=network.target

[Service]
User=merc
WorkingDirectory=/home/merc
ExecStart=/home/merc/merc-server serve
ExecStop=/home/merc/merc-server stop
Restart=on-failure

[Install]
WantedBy=multi-user.target
```

After a crash the server refuses to start until you choose (`merc-server restore` or
`--allow-dirty`), so `Restart=on-failure` will not run it on a half-finished tick by itself.

Old forms: `./server console` → `merc-server serve --allow-dirty`,
`./server` → `merc-server serve` (or `./start.sh` for a tmux session), `./server pop|rem|light|skill|load|save` →
`populate|remove|lights|skills|load-chars|save-chars`, `./password <name>` →
`reset-password <name>`, `./respawn <n>` → `respawn <n>`.

## Settings
The server reads `server.conf` from its directory (next to `.dat`) at start-up; without
it, defaults are used. `make install` puts a commented `server.conf.example` there and
creates `server.conf` from it if there is none. Currently:
* `export_dir`: where the god command `#save <player>` exports a player's login file
  (`<name>.moa`, the file the client opens with "Load") for account recovery.
  Default `.save`; created if missing.
* `checkpoint_minutes` / `checkpoint_keep` / `checkpoint_dir` (15 / 4 / `.checkpoint`): consistent
  copies of the world. The live files are changed in place, so a crash can leave a half-finished
  tick in them; after one, `serve` refuses to start and offers `merc-server restore` (back to the
  newest checkpoint; the replaced files are kept in `.checkpoint/replaced-*`) or `--allow-dirty`.
* `console_warnings` (1): while the server runs, show warnings on the console (lines about
  errors, failures, panics, "Server too slow"; at most 10 a minute). Player chat never counts.
* `log_time_format` (`classic`): `iso` writes `2026-11-22 00:02:39` instead of `22.11.26 00:02:39`.
* `log_max_mb` / `log_keep` (50 / 5): the log rotates by size into `server.log.1` ... `.5`
  (0 = never; SIGHUP still reopens the file for an external logrotate).
* `god_password_hash`: hash of the creator password (players who say it become a greater
  god). Make it with `openssl passwd -6`. Empty by default: nobody can. Keep `server.conf`
  private (`chmod 600`).

## Code
The server is C++20 (`g++`), being moved step by step from the original C to a
class-based design. Its data files and network protocol stay byte-identical to the
original, so existing clients and world data keep working. The web tools (`acct.c`,
`info.c`) are still C and share `data.h` with the server.

`merc-server simulate --ticks N --seed S [--script F] [--capture F]` runs the game without
network, with a fixed random seed, a simulated clock and optional scripted players
(see the top of `sim.cpp`). The same data, seed and script always give the same
results, which is how each refactoring step is checked against the previous one.
Run it on a copy of the data: it changes the files like the real server.

## Tests
`make test` builds and runs the unit tests (`tests/`, [doctest](../third_party/doctest/)):
command line, settings, log, checkpoints and restore, the world files, entity handles,
admin/ban/console commands, the line editor, game helpers, and a deterministic simulated
session. They work on temporary copies of the repo's world. `make test-asan` runs them under
AddressSanitizer. The client has its own `make test` (Source/Client).

`make check` runs everything to do before a commit: the unit tests, the golden run (the game
still behaves exactly like the original server), the on-disk layout check and a real login
over the network (also under AddressSanitizer). It needs gdb and python3. See
[tests/README.md](tests/README.md).

## Web UI
* Open a browser and navigate to `localhost/cgi-imp/acct.cgi`
* Edit items, NPCs and templates
* **REMEMBER** This is editing the **LIVE** Server data, so be cautious, make backups.

## Website
* The regular website should be hosted at `localhost`

# Old README Info:
Please read the LICENSE

There is a bug somewhere if the server finds lost items (garbage collection) or
lost links!

Take great care not to call `act_xxx()` twice from a driver!

`MAXCHARS` may not exceed `0x7fff` since `0x8000` is used as a flag for
`do_look_depot()` in `svr_do` and `svr_tick`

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
