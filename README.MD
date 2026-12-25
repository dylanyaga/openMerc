# openMerc

![openMerc Screenshot](openMerc.png?raw=true "openMerc Screenshot")

The source code of **Mercenaries of Astonia v2**, the 1997–2001 online role-playing game by
Daniel Brockhaus, kept alive and brought up to date. The server and the client both build and
run on today's systems: 64-bit Linux, plus 64-bit Windows for the client.

The game itself plays as it always did, minus a handful of long-standing bugs that are now fixed
(see [Bugs fixed along the way](#bugs-fixed-along-the-way)). Everything around it has been rebuilt:
how it is built, run, saved, administered and tested.

## From the original to now

The code has three states: two are tags, and the current one is the main branch:

| State | What it is |
|---|---|
| `v2-legacy` (tag) | the original release: 32-bit, Borland C++ and DirectDraw for the client, a memory-mapped `.dat` world, a custom binary protocol, CGI programs for the web |
| `modernized-wirecompatible` (tag) | the first modernization: 64-bit Linux and Windows, C++20, SDL3, a SQLite world, the web site, and the **wire protocol and file formats left exactly as they were**, proven by a golden run after every step |
| the main branch (now) | the same game without that promise: backwards compatibility was dropped on purpose (2026-12-12) so the code could be cleaned up properly. This is the code you are reading; the tags above are the older states |

What the third step changed, in short:
- **A new protocol.** Client and server talk Protocol Buffers (one schema,
  [`Source/Common/proto/merc.proto`](Source/Common/proto/merc.proto), with a version number the login
  checks). The original client and the original packet layout are no longer supported.
- **Records in the layout the compiler wants.** The packed 32-bit record layout (and with it
  `import-dat`) is gone; the world lives in `world.db` and its field tables, and the `.dat` files
  of an old server can only be brought in with the `modernized-wirecompatible` tag.
- **A character's data has names.** The anonymous `data[]` and `text[]` slots became named fields
  by kind (a player's bank, an NPC's resting place, a corpse's age).
- **Settings are text.** The client keeps its settings in `merc.toml` and its window layout in
  `layout.toml`; an old `merc.dat` is read once when there is no `merc.toml`. The `.moa` account
  files keep their format.
- **A GPU renderer** (SDL_GPU, Vulkan) took the place of the software one. It draws weather, spell pictures, an isometric minimap and
  smooth movement between the game's 18 ticks a second.
- **Light and shadows.** A sun that moves, lamps and spells light what they reach; walls, shut doors, things and people
  throw shadows. Mirrors show who stands in front of them.
- **Floating windows.** The interface is a set of windows you can move, resize, roll up, lock and
  close, and a Menu window brings them back. The original 800x600 interface is gone.
- **Weather and areas as content.** Weather zones (rain, snow, fog, clouds, ash, diamond dust, with
  a climate per season and a world wind), named areas and the crafting recipes are text files in
  `content/` like the map.
- **Studio**, an editor for all of that content and for the players, in [`Source/Studio`](Source/Studio/README.MD). It
  replaces the old web World Builder.
- **Tests that test the code.** Mechanism tests build their own small world and assert named rules
  instead of hashing the shipped world, so editing the content does not break them; only the
  content tests read it, and a check makes sure of that (see
  [`Source/Server/tests/README.MD`](Source/Server/tests/README.MD)).

## What's new (the 2026 modernization)

### The client
- **Native 64-bit Linux and Windows** from one code base, on [SDL3](https://www.libsdl.org/).
  It no longer needs DirectDraw, the old Borland compiler or the DLL workarounds that kept the
  original running on Windows 10.
- **A modern interface layout**: the world view fills the window and scales in whole-number
  steps, and the panels (stats, character, backpack, spells, map, hotkeys, chat) are floating
  windows you can move, resize, lock, roll up and close; the Menu window opens them again. The
  original 800x600 interface is gone.
- **An in-game setup screen** replaces the old Win32 dialog. It starts in a window and goes
  fullscreen after login; **Alt+Enter** switches between the two.
- **Linux desktop install:** `make install` adds the game to your application menu, with its icon.
- **Modern C++20 inside:** the old C program is now split into clear parts. The operating system
  (window, sound, network, system calls), the drawing and the connection to the server are
  interfaces behind one place each, so a new platform or renderer can be added without
  rewriting the game. The packets the server sends are one table of named kinds, and what the
  client sends are typed commands.
- **Your account files still work:** `.moa` files from the original client load unchanged. The
  settings moved to a text file, `merc.toml`; an old `merc.dat` is read once.

### The server
- **Modern C++20**, refactored step by step from the original C. The game logic is now split
  into clear parts (NPCs, items, skills, spells, storage, network, web), with named constants
  where there were magic numbers. A player, an NPC and a companion follow the same rules built
  from small named parts instead of scattered special cases.
- **A new network protocol** (Protocol Buffers, versioned). Clients and servers must be built
  from the same version; the original client no longer connects.
- **One `merc-server` command** replaces the old programs and scripts:
  - `serve` runs the server with a live console: line editing, history, Tab completion.
  - `attach`, `status` and `stop` reach a running server from another terminal.
  - Also maintenance jobs, password resets and bash completion.
- **Runs as a systemd service** with crash recovery. `stop 5 "server update"` warns the players
  before shutting down.
- **Settings in `server.conf`**, nothing hard-coded. A built-in log file rotates by itself.

### Saving the world
- **A SQLite database** (`world.db`) replaces the memory-mapped `.dat` files. The world is saved
  every 10 seconds, and within a second after logins, trades and changes to a player from outside.
- **Each save is one consistent moment**, so a crash never leaves a half-written world. After a
  crash the server simply starts again from the last save.
- **Checkpoints:** automatic database backups you can go back to (`merc-server restore`).
- **The world's content is readable text:** the kinds of characters and items, the map, the NPCs and items placed on it, the weather
  zones, the areas and the crafting recipes are TOML files in
  [`Source/Server/content/`](Source/Server/content). A fresh world is built from them,
  `merc-server load-content` brings an edited folder into a world, also into one that people
  are playing in (in Studio: *File > Push to the server*), and `merc-server reload-content`
  also makes all NPCs again (the server must be stopped).
- **Old `.dat` worlds** can only be imported with the `modernized-wirecompatible` tag, which
  still has `import-dat`.

### Web site
- **A new public web site**, served by the game server itself behind
  [Caddy](https://caddyserver.com/) (automatic HTTPS). The status, who's online, rankings and
  character pages are live from the game, and the site works on phones.
- **A JSON API** for the same data, replacing the old CGI programs.

### Bugs fixed along the way
The game is meant to play as it always did, so every fix is listed in [NEWS.md](NEWS.md). Some of
the ones players notice:
- **Crashes any player could cause are gone:** repairing, dying or using a ring part while
  holding gold used to crash the server, and an over-long character description could abort it.
- **The client no longer trusts the server blindly.** A damaged or hostile server could make the
  old client write outside its memory; every packet is now checked, and a fuzzer keeps trying.
- **Warcry** reaches 10 steps in every direction (it was 9 down and to the right) and no longer
  counts you in "You affected 8 of 9 creatures".
- **Soulstones** now work as described: they raise a weapon's value, turn healing and mana potions
  into the greater ones, only give bonuses you can use, and keep the power you could not take.
- **Rainbow Belts** are made for one class and only carry skills that class can have, instead of
  mixes nobody could use (Warcry with Blast).
- **`#iignore`** really silences a player, and `#help` lists every command with what it does.
- Smaller things: Joe's victim finally says why they want the armor back, NPC conversation
  keywords answer the right questions, town guards call all three nearest helpers, and the client
  no longer loses your login key when the disk is full.

### How it stays correct
- **A golden run** (removed once backwards compatibility was dropped; the tag
  `modernized-wirecompatible` still has it): a scripted, deterministic ten-minute game session
  (`merc-server simulate`) reproduced the original's world and every byte sent to the players
  after every refactoring step.
- **Unit tests** cover both the server and the client: hundreds of server cases. The first ones
  were characterisation tests that recorded what the original code does before it was touched;
  these are being replaced by tests that state their own rules on a small world they build
  themselves. The
  client's own renderer is tested too, without a display or a graphics card.
- **Memory safety:** a deeper check runs the tests under AddressSanitizer and UBSan and fuzzes the
  login and the packets of both programs. Mutation testing (a changed line must break a test)
  was used to find gaps in the tests themselves. An audit found and fixed 27 problems.
- **Other checks:** a real network login (also under AddressSanitizer), the web site
  and its API, and a content shake that edits a copy of the content and runs the tests
  again to find any that still depend on it. All of these run
  with one `make check`.
- **Clean builds:** no compiler warnings, a consistent code style (clang-format), and a clean
  server build in about 20 seconds.

## Getting started

**Run a server** (Linux; tested on Ubuntu):

```sh
cd Source/Server
make deps      # build tools and libraries (apt, sudo)
make run       # a local test world in Source/Server/run (site at http://127.0.0.1:8080/)
```

For a real deployment (`make install`: the systemd service, the website and Caddy), see
[HELP.md](HELP.md).

**Play** (Linux):

```sh
cd Source/Client
sudo apt install libsdl3-dev
make run       # connects to a server on this machine
```

There is no main server: each operator builds the client for their own and packs it for
their players with `make dist SERVER=your.domain` (Linux) or
`make dist PLATFORM=windows SERVER=your.domain` (Windows). Players can also start any client
with `-h <host> -p <port>`.

To build for Windows, run `make PLATFORM=windows`; it cross-compiles from Linux with MinGW-w64.
See [Source/Client/README.MD](Source/Client/README.MD).

## Repository layout

| Where | What |
|---|---|
| [`Source/Server`](Source/Server/README.MD) | the game server: `src/` (by part: `core`, `game`, `net`, `storage`, `web`, `app`), `content/` (the world as text), `site/` (the web site), `tests/` |
| [`Source/Client`](Source/Client/README.MD) | the game client: `src/` (by part: `core`, `app`, `game`, `gfx`, `net`, `platform`), `res/`, `tests/` |
| [`Source/Studio`](Source/Studio/README.MD) | Studio, the content editor (SDL3 and Dear ImGui, Linux and Windows) |
| [`Source/SpriteStudio`](Source/SpriteStudio/README.MD) | openMerc Sprite Studio, which makes character sprites: shape a figure with sliders, dress it, see it move, and put it into the game, where Studio offers it as a look (Linux and Windows) |
| [`Source/Common`](Source/Common/README.MD) | what the programs share: the protocol schema and framing, array sizes, the skill table, flags, and the reading and writing of the content files |
| [`Source/third_party`](Source/third_party/README.MD), [`Source/Client/third_party`](Source/Client/third_party/README.MD) | vendored libraries: SQLite, cpp-httplib, doctest and Dear ImGui; zlib for the client (and nanopb in `Source/Common/third_party`) |
| [`Resources`](Resources/README.MD) | the game's graphics and sounds, and the original archives |
| [`Resources/Graphics`](Resources/Graphics/README.MD) | the pictures, one RGBA PNG for each sprite number, and `art.toml`, which names them and says what they are to the light |
| [`docs/original-notes`](docs/original-notes/README.MD) | the original developers' notes: animations, sprite sets, NPC groups, item use, equipment |
| [`NEWS.md`](NEWS.md) | what changed, by date |

## Tags

The two tags are described in [From the original to now](#from-the-original-to-now):

| Tag | What it is |
|---|---|
| [`v2-legacy`](https://github.com/dylanyaga/openMerc/tree/v2-legacy) | the original code, untouched: 32-bit, Borland C++ and DirectDraw for the client, as released |
| [`modernized-wirecompatible`](https://github.com/dylanyaga/openMerc/tree/modernized-wirecompatible) | the modernization described above (64-bit Linux and Windows, C++20, SDL3, the modern interface) with the **wire protocol left exactly as it was**: the packet codes, their layouts and the `merc.dat` format did not change, and the tests pin them. In principle this client can talk to a running server that has not changed the protocol, and this server to an original client. In practice only this client and this server have been played together; neither has been tried against the original program or another operator's server. |

The main branch continues from that tag. Its work changed the protocol and the file formats (see above), so a client and a server of the two states do not talk to each other.

## Credits and licence

This repository is based on the **Mercenaries of Astonia engine by Daniel Brockhaus**
(<https://brockhaus.org/astonia2.html>). His licence
([Source/Server/LICENSE.MD](Source/Server/LICENSE.MD)) allows any use that credits him and
makes no money; for commercial use, contact him. Credit line: "is based on the Mercenaries of
Astonia engine by Daniel Brockhaus" with a link to <https://brockhaus.org>.

The openMerc modernization (the 64-bit Linux and Windows builds, the C++20 client and server,
the redesigned server, the modern interface and the tests) is the work of **Dylan Yaga**. If you
use this version, please credit both: "based on the Mercenaries of Astonia engine by Daniel
Brockhaus, modernized as openMerc by Dylan Yaga". Non-commercial use only, as the original
licence asks.
