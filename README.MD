# openMerc

![The temple of Skua at night: a Mercenary casts Bless](openMerc.png?raw=true "The temple of Skua at night: a Mercenary casts Bless")

The source code of **Mercenaries of Astonia v2**, the 1997–2001 online role-playing game by
Daniel Brockhaus, kept alive and developed further. Everything needed to run and change the game is here:

- a **server** for Linux, with its own web site,
- a **client** for Linux and Windows,
- **Studio**, the editor for the world: map, items, NPCs, quests, dialogue, pictures,
- **Sprite Studio**, which makes new characters for people who cannot draw sprites,
- the game's world as text files, and its pictures and sounds.

It is still the game of 2001: the races, the ranks, the Labyrinth, the Black Stronghold. It no longer plays exactly
as it did, though. There are quests and a quest log, weather, light and shadows, a new interface, and many old bugs
are fixed. [NEWS.md](NEWS.md) lists by date what players notice.

## Getting started

You need 64-bit Linux to build everything here (tested on Ubuntu 26.04). The Windows programs are built on Linux too.

**Run a server:**

```sh
cd Source/Server
make deps      # build tools and libraries (apt, sudo)
make run       # a local test world in Source/Server/run (site at http://127.0.0.1:8080/)
```

For a real deployment (`make install`: the systemd service, the web site and Caddy), see [HELP.md](HELP.md).

**Play:**

```sh
cd Source/Client
sudo apt install libsdl3-dev
make run       # connects to a server on this machine
```

The client needs a graphics card with a Vulkan driver, on Linux and on Windows.

There is no main server: each operator builds the client for their own and packs it for
their players with `make dist SERVER=your.domain` (Linux) or
`make dist PLATFORM=windows SERVER=your.domain` (Windows). Players can also start any client
with `-h <host> -p <port>`. Server and client have to be built from the same version. More in
[Source/Client/README.MD](Source/Client/README.MD).

**Change the world or make a character:**

```sh
cd Source/Studio && make run          # the editor
cd Source/SpriteStudio && make run    # new characters
```

Both also need `libsdl3-dev`. `make PLATFORM=windows` builds them, and the client, for Windows with MinGW-w64.

## Repository layout

| Where | What |
|---|---|
| [`Source/Server`](Source/Server/README.MD) | the game server: `src/` (by part: `core`, `game`, `net`, `storage`, `web`, `app`), [`content/`](Source/Server/content/README.MD) (the world as text), `site/` (the web site), [`tests/`](Source/Server/tests/README.MD) |
| [`Source/Client`](Source/Client/README.MD) | the game client: `src/` (by part: `core`, `app`, `game`, `gfx`, `net`, `platform`), `res/`, `tests/` |
| [`Source/Studio`](Source/Studio/README.MD) | openMerc Studio, the editor of the content, the pictures and the players (Linux and Windows) |
| [`Source/SpriteStudio`](Source/SpriteStudio/README.MD) | openMerc Sprite Studio: shape a figure with sliders, dress it, see it move, and put it into the game, where Studio offers it as a look (Linux and Windows) |
| [`Source/Common`](Source/Common/README.MD) | what the programs share: the protocol, the rules both sides need, the reading and writing of the content files and of the sprites |
| [`Source/third_party`](Source/third_party/README.MD), [`Source/Client/third_party`](Source/Client/third_party/README.MD), [`Source/Common/third_party`](Source/Common/third_party/nanopb/README.md) | libraries copied into the repository: SQLite, cpp-httplib, doctest and Dear ImGui; zlib; nanopb |
| [`Resources`](Resources/README.MD) | the pictures ([`Sprites`](Resources/Sprites/README.MD)), the characters of Sprite Studio (`Figures`), the sounds, and the original archives |
| [`docs/original-notes`](docs/original-notes/README.MD) | the original developers' notes: animations, sprite sets, NPC groups, item use, equipment |
| [`NEWS.md`](NEWS.md) | what changed for players, by date |

## What is different from the original

### The game
- **Quests:** more than forty, with a "!" over whoever has one for you, a quest log and a choice of rewards. Quest
  items are only there for those on the quest.
- **Light and shadows:** the sun moves, lamps and spells light what they reach, and walls, shut doors, things and people
  throw shadows. Mirrors show who stands in front of them.
- **Weather:** rain, snow, fog, clouds, ash and diamond dust, by zone and season, with a wind that moves the plants.
- **A new interface:** the world fills the window, and stats, character, backpack, spells, map, hotkeys, chat and quests
  are floating windows you can move, resize, roll up, lock and close. The original 800x600 interface is gone.
- **Smooth movement** between the game's 18 ticks a second, zoom with the mouse wheel, an isometric minimap, new pictures
  for spells, and a box that says what an item is and does when you point at it.
- **Fixed rules:** spells, soulstones, belts, companions, graves and much else now do what they say. Crashes
  that any player could cause are gone.

### The client
- **Native 64-bit Linux and Windows** from one code base, on [SDL3](https://www.libsdl.org/), drawing on the
  graphics card (SDL_GPU). DirectDraw and the Borland compiler are gone.
- **A setup screen in the game** replaces the old Win32 dialog. The game starts in a window and goes fullscreen after
  login; **Alt+Enter** switches between the two. `make install` adds it to the application menu of a Linux desktop.
- **Settings as text** in `merc.toml`, the windows in `layout.toml`. The `.moa` account files keep their format, and an
  old `merc.dat` is read once.
- **It does not trust the server blindly:** every packet is checked before it is used, and a fuzzer keeps trying.

### The server
- **A new network protocol:** Protocol Buffers, one schema
  ([`Source/Common/proto/merc.proto`](Source/Common/proto/merc.proto)) and a version number that the login checks. The
  original client can no longer connect.
- **One `merc-server` command** replaces the old programs and scripts. `serve` runs the server with a live console (line
  editing, history, Tab completion), `attach`, `status` and `stop` reach a running one, others do maintenance.
- **A systemd service** that starts again after a crash. `merc-server stop 5 "server update"` warns the players first.
- **A database** (`world.db`, SQLite) replaces the memory-mapped `.dat` files. The world is saved every ten seconds,
  and within a second after logins and trades. Each save is one consistent moment, so nothing is ever half-written, and
  there are checkpoints to go back to.
- **Settings in `server.conf`**, a log file that rotates by itself, and passwords stored only as a value that cannot be
  turned back.
- **A web site** served by the game itself behind [Caddy](https://caddyserver.com/) (automatic HTTPS): status, who is
  online, rankings and character pages, live from the game, and a JSON API for the same data.

### The world and its pictures
- **Text files:** the map, the kinds of characters and items, those placed on the map, quests, what NPCs know, weather zones,
  areas, recipes and treasures are TOML files in [`Source/Server/content`](Source/Server/content/README.MD). A new
  world is built from them.
- **Changes reach a running game:** `merc-server load-content` (in Studio: *File > Push to server*) brings edited files into a
  world while people play in it.
- **Pictures with names:** a sprite is a PNG file in a folder that says what it shows (`things/lamps/...`), with a small text file
  beside it where needed. Nobody has to deal with sprite numbers any more.
- **Studio** edits all of that, and the players. It replaces the old web World Builder.
- **Sprite Studio** draws all 392 pictures of a character from one text file: people, lizards, spiders, skeletons.

### The code
- **C++20 throughout**, taken apart step by step from the original C: clear parts, named fields and constants where
  there were numbered slots and magic numbers.
- **More than 2,800 unit tests** in the four programs. Most build a small world of their own, so editing the content does not
  break them.
- **`make check`** (server) and **`make test`** (the others) also run a real login over the network, the web site,
  random play by made-up players, picture tests of the client's renderer that need no display, and checks of the code's
  style. **`make test-deep`** repeats the tests under AddressSanitizer and UndefinedBehaviorSanitizer and fuzzes what
  comes in over the network and from files.

## The original and the states in between

| State | What it is |
|---|---|
| [`v2-legacy`](https://github.com/dylanyaga/openMerc/tree/v2-legacy) (tag) | the original code as released: 32-bit, Borland C++ and DirectDraw for the client, a memory-mapped `.dat` world, a custom binary protocol, CGI programs for the web |
| [`modernized-wirecompatible`](https://github.com/dylanyaga/openMerc/tree/modernized-wirecompatible) (tag) | the first modernization: 64-bit Linux and Windows, C++20, SDL3, a SQLite world and the web site, with the **wire protocol and the file formats left exactly as they were**. A recorded ten-minute session had to come out the same, byte for byte, after every step |
| the main branch | what you are reading. Compatibility was given up on purpose on 2026-12-12, so that the code could be cleaned up properly and the game could go on |

In principle the client of `modernized-wirecompatible` can talk to a server that never changed the protocol, and its
server to an original client. In practice only that client and that server have been played together; neither has been
tried against the original program or another operator's server.

The world of an old server (`.dat` files) can only be imported with that tag (`import-dat`). Its programs and those of the main
branch do not talk to each other.

## Credits and licence

This repository is based on the **Mercenaries of Astonia engine by Daniel Brockhaus**
(<https://brockhaus.org/astonia2.html>). His licence
([Source/Server/LICENSE.MD](Source/Server/LICENSE.MD)) allows any use that credits him and
makes no money; for commercial use, contact him. Credit line: "is based on the Mercenaries of
Astonia engine by Daniel Brockhaus" with a link to <https://brockhaus.org>.

The openMerc modernization (the 64-bit Linux and Windows builds, the C++20 client and server,
the redesigned server, the modern interface, Studio, Sprite Studio and the tests) is the work of **Dylan Yaga**. If you
use this version, please credit both: "based on the Mercenaries of Astonia engine by Daniel
Brockhaus, modernized as openMerc by Dylan Yaga". Non-commercial use only, as the original
licence asks.
