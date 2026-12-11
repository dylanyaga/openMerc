# openMerc

![openMerc Screenshot](openMerc.png?raw=true "openMerc Screenshot")

The source code of **Mercenaries of Astonia v2**, the 1997–2001 online role-playing game by
Daniel Brockhaus, kept alive and brought up to date. The server and the client both build and
run on today's systems: 64-bit Linux, plus 64-bit Windows for the client.

The game itself plays exactly as it always did. Everything around it has been rebuilt: how it is
built, run, saved, administered and tested.

## What's new (the 2026 modernization)

### The client
- **Native 64-bit Linux and Windows** from one code base, on [SDL3](https://www.libsdl.org/).
  It no longer needs DirectDraw, the old Borland compiler or the DLL workarounds that kept the
  original running on Windows 10.
- **An in-game setup screen** replaces the old Win32 dialog. It starts in a window and goes
  fullscreen after login; **Alt+Enter** switches between the two.
- **Linux desktop install:** `make install` adds the game to your application menu, with its icon.
- **Your account files still work:** `merc.dat` and `.moa` files from the original client load
  unchanged, byte for byte.

### The server
- **Modern C++20**, refactored step by step from the original C. The game logic is now split
  into clear parts (NPCs, items, skills, storage, network, web), with named constants where
  there were magic numbers.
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

### How it stays correct
- **A golden run:** a scripted, deterministic ten-minute game session (`merc-server simulate`)
  must reproduce the recorded world and every byte sent to the players. It ran after every
  refactoring step.
- **Unit tests** cover both the server and the client.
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
| `Source/third_party`, `Source/Client/third_party` | vendored libraries: SQLite, cpp-httplib, doctest; zlib and libpng for the client |
| `Resources` | the game's graphics and sounds, and the original archives |
| [`Resources/Graphics`](Resources/Graphics/README.md) | tools that extract the original sprites from the source archive and convert them to RGBA PNGs |
| [`docs/original-notes`](docs/original-notes/README.md) | the original developers' notes: animations, sprite sets, NPC groups, item use, equipment |
| [`NEWS.md`](NEWS.md) | what changed, by date |

The untouched original 32-bit code is the [`v2-legacy`](https://github.com/dylanyaga/openMerc/tree/v2-legacy) tag.

## Credits and licence

This repository is based on the **Mercenaries of Astonia engine by Daniel Brockhaus**
(<http://www.brockhaus.org/merc2.html>). His licence
([Source/Server/LICENSE.MD](Source/Server/LICENSE.MD)) allows any use that credits him and
makes no money; for commercial use, contact him.
