# openMerc server
* Get the Repo
* Run `chmod +x setup.sh`
* Run `./setup.sh`
* Change directories to `/home/merc/`
* Run the server with: `./server console`, `CTRL + C` will shutdown
* After further changes, run `make` to build and `make install` to deploy (existing world data is kept; `make install-data` replaces it)

## Settings
The server reads `server.conf` from its directory (next to `.dat`) at start-up; without
it, defaults are used. `make install` puts a commented `server.conf.example` there and
creates `server.conf` from it if there is none. Currently:
* `export_dir`: where the god command `#save <player>` exports a player's login file
  (`<name>.moa`, the file the client opens with "Load") for account recovery.
  Default `.save`; created if missing.
* `god_password_hash`: hash of the creator password (players who say it become a greater
  god). Make it with `openssl passwd -6`. Empty by default: nobody can. Keep `server.conf`
  private (`chmod 600`).

## Code
The server is C++20 (`g++`), being moved step by step from the original C to a
class-based design. Its data files and network protocol stay byte-identical to the
original, so existing clients and world data keep working. The web tools (`acct.c`,
`info.c`) and `respawn`/`password` are still C and share `data.h` with the server.

`./server simulate <ticks> <seed> [script|-] [capture-file]` runs the game without
network, with a fixed random seed, a simulated clock and optional scripted players
(see the top of `sim.cpp`). The same data, seed and script always give the same
results, which is how each refactoring step is checked against the previous one.
Run it on a copy of the data: it changes the files like the real server.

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
