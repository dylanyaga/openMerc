# openMerc

![openMerc Screenshot](openMerc.png?raw=true "openMerc Screenshot")

The source code of **Mercenaries of Astonia v2**, the 1997–2001 online role-playing game by
Daniel Brockhaus, kept alive and brought up to date. The server and the client both build and
run on today's systems: 64-bit Linux, plus 64-bit Windows for the client.

The game itself plays as it always did, minus a handful of long-standing bugs that are now fixed
(see [Bugs fixed along the way](#bugs-fixed-along-the-way)). Everything around it has been rebuilt:
how it is built, run, saved, administered and tested.

## What's new (the 2026 modernization)

### The client
- **Native 64-bit Linux and Windows** from one code base, on [SDL3](https://www.libsdl.org/).
  It no longer needs DirectDraw, the old Borland compiler or the DLL workarounds that kept the
  original running on Windows 10.
- **A modern interface layout**: panels docked around the world view, which fills
  the window and scales in whole-number steps. The original 800x600 interface is gone.
- **An in-game setup screen** replaces the old Win32 dialog. It starts in a window and goes
  fullscreen after login; **Alt+Enter** switches between the two.
- **Linux desktop install:** `make install` adds the game to your application menu, with its icon.
- **Modern C++20 inside:** the old C program is now split into clear parts. The operating system
  (window, sound, network, system calls), the drawing and the connection to the server are
  interfaces behind one place each, so a new platform or renderer can be added without
  rewriting the game. The packets the server sends are one table of named kinds, and what the
  client sends are typed commands.
- **Your account files still work:** `merc.dat` and `.moa` files from the original client load
  unchanged, byte for byte.

### The server
- **Modern C++20**, refactored step by step from the original C. The game logic is now split
  into clear parts (NPCs, items, skills, spells, storage, network, web), with named constants
  where there were magic numbers. A player, an NPC and a companion follow the same rules built
  from small named parts instead of scattered special cases.
- **The original protocol, byte for byte:** existing clients still connect.
- **One `merc-server` command** replaces the old programs and scripts:
  - `serve` runs the server with a live console: line editing, history, Tab completion.
  - `attach`, `status` and `stop` reach a running server from another terminal.
  - Also maintenance jobs, password resets and bash completion.
- **Runs as a systemd service** with crash recovery. `stop 5 "server update"` warns the players
  before shutting down.
- **Settings in `server.conf`**, nothing hard-coded. A built-in log file rotates by itself.

### Saving the world
- **A SQLite database** (`world.db`) replaces the memory-mapped `.dat` files. The world is saved
  every 10 seconds, and within a second after logins, trades and admin edits.
- **Each save is one consistent moment**, so a crash never leaves a half-written world. After a
  crash the server simply starts again from the last save.
- **Checkpoints:** automatic database backups you can go back to (`merc-server restore`).
- **Old worlds come along:** an existing server's `.dat` files are imported once
  (`merc-server import-dat`).
- **The world's content is readable text:** the templates, the map and the placed items are
  TOML files in [`Source/Server/content/`](Source/Server/content). A fresh world is built from them.

### Web site and admin app
- **A new public web site**, served by the game server itself behind
  [Caddy](https://caddyserver.com/) (automatic HTTPS). The status, who's online, rankings and
  character pages are live from the game, and the site works on phones.
- **A JSON API** for the same data, replacing the old CGI programs.
- **A web admin app** replaces the old World Builder.
  - Logins with roles (admin, builder, moderator), and every change is recorded in an audit log.
  - It edits character and item templates and players in the running game, and downloads a
    player as a `.moa` file.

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
- **Unit tests** cover both the server and the client: hundreds of server cases, many of them
  characterisation tests that record what the original code does before it is touched. The
  client replays a recorded server session with scripted mouse and keys at two window sizes and
  compares every drawn frame, every sound and every command it sends.
- **Memory safety:** a deeper check runs the tests under AddressSanitizer and UBSan and fuzzes the
  login and the packets of both programs. Mutation testing (a changed line must break a test)
  was used to find gaps in the tests themselves. An audit found and fixed 27 problems.
- **Other checks:** the original on-disk record layout, a real network login (also under
  AddressSanitizer), and the web API and admin app against recorded answers. All of these run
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
| `Source/Common` | the headers the server and the client share: packet codes, field helpers, array sizes, the skill table |
| `Source/third_party`, `Source/Client/third_party` | vendored libraries: SQLite, cpp-httplib, doctest; zlib and libpng for the client |
| `Resources` | the game's graphics and sounds, and the original archives |
| [`Resources/Graphics`](Resources/Graphics/README.md) | tools that extract the original sprites from the source archive and convert them to RGBA PNGs |
| [`docs/original-notes`](docs/original-notes/README.md) | the original developers' notes: animations, sprite sets, NPC groups, item use, equipment |
| [`NEWS.md`](NEWS.md) | what changed, by date |

## Tags

| Tag | What it is |
|---|---|
| [`v2-legacy`](https://github.com/dylanyaga/openMerc/tree/v2-legacy) | the original code, untouched: 32-bit, Borland C++ and DirectDraw for the client, as released |
| [`modernized-wirecompatible`](https://github.com/dylanyaga/openMerc/tree/modernized-wirecompatible) | the modernization described above (64-bit Linux and Windows, C++20, SDL3, the modern interface) with the **wire protocol left exactly as it was**: the packet codes, their layouts and the `merc.dat` format did not change, and the tests pin them. In principle this client can talk to a running server that has not changed the protocol, and this server to an original client. In practice only this client and this server have been played together; neither has been tried against the original program or another operator's server. |

Later work that changes the protocol (bigger view, a longer backpack, 64-bit data on the wire) will not be wire-compatible and will get its own tag.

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
