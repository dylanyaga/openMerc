# openMerc Client

The client runs natively on Linux and Windows. Both builds use the same code
and an SDL3 backend. It previously built as a 32-bit Windows program with
Borland C++ 5.5 and DirectDraw (see the `v2-legacy` tag).

## Build folders
* `build/linux/` and `build/windows/`: the runnable games. The program is linked
  straight into them, next to the graphics, sounds and cursors; your `merc.dat` and
  `.moa` files live there too.
* `build/obj/linux/`, `build/obj/windows/`, `build/obj/test/`: the compiled pieces
  and the unit tests. Nothing to start there.

`make clean` removes the platform's build but keeps `merc.dat` and `*.moa` in its
game folder.

## Building on Linux (the default)
* Install the libraries: `sudo apt install libsdl3-dev`
* `make`: builds the runnable client in `build/linux/`
* `make run`: builds and starts it (start the server first, e.g. `make run` in `Source/Server`)

The program can also be started directly (`build/linux/openmerc`);
it switches to its own folder. The machine ID is kept in `~/.local/share/openMerc/machine_id`.

* `make install`: installs the game for the current user in
  `~/.local/share/openMerc/` with an application-menu launcher and icon (no sudo).
  Copy your `merc.dat` there to keep your account; install never overwrites it.
* `make uninstall`: removes the program, launcher and icons, but keeps
  `merc.dat`, `.moa` files and the machine ID.

The icons in `res/icons/` are `tlb.ico` (32x32) scaled up 2x/4x/8x with nearest-neighbour.

## Building for Windows (MinGW-w64 cross-compile from Linux)
* Install the compiler: `sudo apt install gcc-mingw-w64-x86-64 curl`
* `make PLATFORM=windows`: builds the runnable client in `build/windows/` (`openMerc.exe`
  with `SDL3.dll`). On first use it downloads the official SDL3 MinGW developer release
  into `deps/` and checks its SHA-256 (`make PLATFORM=windows deps` does only that).
* `make PLATFORM=windows run`: builds and starts it under Wine (`./run_wine.sh [client-dir]`, own Wine prefix)

The Windows build keeps the original's machine ID in the registry, so existing
players keep it. zlib and libpng are built from `third_party/` for both platforms.

`compat.h` maps the Borland runtime functions the code uses (`random`, `findfirst`, ...)
onto standard ones. `struct pdata` is packed because Borland compiled with byte packing
and `merc.dat` stores it raw; the `_Static_assert`s in `client.h` keep `merc.dat`
compatible, and the same file works on both platforms.

## Source layout
The sources are in `src/`, one folder per part of the client; includes are written
from `src/` (`#include "gfx/render.h"`):

| Folder | What is in it |
|---|---|
| `src/core/` | `common.h` (game constants and structs, the server address), `client.h` (the client-wide declarations: `pdata`, `key`, the shared state), `compat.h` (the Borland runtime) |
| `src/app/` | `main.c` (start-up, input routing), `options.c` (`merc.dat`, `.moa` files), `setup_screen.c` (the setup screen) |
| `src/game/` | `engine.c` (the game loop and game view, `eng_*`), `input.c` (mouse and commands in the game), `layout.c` (where each interface panel sits; engine.c and input.c place everything relative to these) |
| `src/gfx/` | `render.c` (the software renderer, `render_*`: frames drawn in memory), `sprite_files.c` (loading `gx00`/`pnglib`, the sprite packer) |
| `src/net/` | `protocol.c` (connecting, logging in, the server's packets `sv_*`), `packet.h` (packet fields) |
| `src/platform/` | the OS layer (below) and `keys.h` (key codes) |

`res/` holds the files that go into the game folder or the Windows exe: cursors, icons,
the setup screen background, `merc.rc`/`merc.rh`/`tlb.ico` (the exe's icon and version)
and the Linux `.desktop` template.

## Display
The game draws each frame in memory (RGB565) and presents it once per frame through the
platform layer. The setup screen (800x600) starts in a window; the game goes borderless
fullscreen after login; **Alt+Enter** toggles a resizable window.

Two interfaces (setup screen option **Classic 800x600**, kept in `merc.dat`):

- **Modern** (the default): the frame is as big as the screen, shown at a whole-number scale
  so the pixel art stays sharp (1x on a 1080p or 1440p screen, 2x on 4K). The world fills
  the middle and shows everything the server sends; around it the panels of the original
  interface, cut from its frame picture: on the left titled sections of one width: Attributes,
  Skills and Spells (only the learned ones; the lists grow as they are learned), Update, and
  the minimap at twice the size at the bottom; on the right Active Spells at the top (each with a bar
  and, once the client has timed a sixteenth of it, the time left), a Character panel (the equipment in a
  column on each side of a larger portrait, red/orange/purple bars, the vitals and values
  below), the Backpack (all 40 slots, the purse along its bottom: a pile of gold and one of
  silver with the amounts; clicking one opens a window to take an amount onto the cursor,
  never more than you have), the Autowalk compass (the original's four brown squares
  around its centre, each with an arrow point and its letter: click one to walk that way)
  and the buttons; a wide chat at the
  bottom. The skill list scrolls only when the learned skills don't fit (down to 1024x768).
- **Classic**: the original 800x600 interface, stretched to fit with black bars.

`src/game/layout.c` places the panels (`layout_classic`, `layout_modern`); engine.c draws
and input.c hit-tests everything relative to them.

## Platform layer
Everything OS-specific goes through `src/platform/platform.h`: window, display, input, timing,
networking, threads, message boxes, file dialogs and the machine ID.
* `platform_sdl.c`: window, display, input (translated to Windows VK codes, which the
  game logic uses), cursors (the original `.cur` files), dialogs, clipboard
* `sound_sdl.c`: sound effects
* `net_win32.c`, `sys_win32.c` (Windows) / `net_posix.c`, `sys_posix.c` (Linux):
  networking, single-instance check, machine ID, system info

Only the `*_win32.c` files include `<windows.h>`. Packet fields are read and written
with the helpers in `packet.h` (little-endian, unaligned), never by pointer casts.

## The server it connects to
There is no main server: whoever runs a server builds the client for it. The address is built
in with `SERVER`:
* `make SERVER=play.example.org` (port 5555) or `make SERVER=play.example.org:5556`
* `make PLATFORM=windows SERVER=play.example.org` for the Windows build
* without `SERVER`: `127.0.0.1:5555`, a server on the same machine (`make run` in `Source/Server`)

A host name or an IPv4 address. Changing `SERVER` rebuilds only what depends on it.

## Packages for players
`make dist SERVER=play.example.org` (Linux) and `make dist PLATFORM=windows SERVER=play.example.org`
build the client for your server and pack it in `dist/`:
* Linux: `openMerc-linux-<server>.tar.gz`, with SDL3 bundled (`libSDL3.so.0`; the program looks in
  its own folder first). It runs on systems with a glibc at least as new as the one SDL3 was
  built for on your machine; PLAYERS.txt states the version (the program alone needs 2.34).
* Windows: `openMerc-windows-<server>.zip` (with `SDL3.dll`).

Both hold the game files, `PLAYERS.txt` (how to start it, the server, `-h`/`-p`) and the licences
(Mercenaries of Astonia, SDL3), and never your own `merc.dat` or `.moa` files. Attach them to a
GitHub Release or share them however you like.

Players can still pick another server when starting the client, without rebuilding:
`openmerc -h <host> -p <port>` (on Windows: `openMerc.exe -h <host> -p <port>`, e.g. in a
shortcut). A second client at the same time is allowed only for a server on 127.0.0.1.


# Enable Sprite Packer
* `common.h` - uncomment `//#define DOCONVERT  // enable sprite packer`

This will take graphics from the `gfx` folder and make the packed `.dat` and `.idx` files
`TODO:` Check to see if it needs ALL graphics, or can append/replace.

## Tests
`make test` (any `PLATFORM`; builds natively) runs the unit tests in `tests/` (doctest from
`../third_party/doctest`): packet field helpers, the Borland `random()`, `merc.dat` and `.moa`
saving/loading (including the Borland byte layout), the setup screen's Name rule, and the
server packet parser (`protocol.c`, linked as it is: what a broken server sends is rejected).
It also checks the code style (`Source/.clang-format`, the same as the server's); `make format`
fixes it.

`make test` also runs the screen replay (`make check-screens`, `tests/screens/README.md`): a
recorded server session plus scripted mouse and keyboard input played through the Linux client
in the classic layout and the modern one at 1920x1080 and 1366x768, with every drawn frame
compared to a reference. Renderer and layout changes that must not change
the picture are proven with it; `make record-screens` records a deliberate change.


`make fuzz` (Linux, needs clang; not part of `make test`) runs libFuzzer over what the server
sends (`tests/fuzz/fuzz_packets.c`): each input is parsed as one tick by the client's own
packet code and drawn, in a build with AddressSanitizer and UndefinedBehaviorSanitizer
(`build/obj/fuzz`, never `build/linux`). `FUZZ_TIME` (seconds, default 600) and `FUZZ_JOBS`
(default 8) set the run; the seeds are the ticks of the screen replay's session
(`tests/fuzz/make_seeds.py`; `FUZZ_CAPTURE=` takes another capture) plus one packet per command
byte. Crashes and hangs land in `build/obj/fuzz/crash/`; `cd build/obj/fuzz && ./fuzz_packets FILE`
replays one. The harness stubs the network and the machine ID, so a run touches nothing outside
`build/obj/fuzz`.
`make fuzz-check` replays `tests/fuzz/regressions/` (one input per bug the fuzzer found, named
after it) through the fuzz build, a second time from a long game folder path: none may crash or
hang. `make test` runs it too when clang is installed (and says so when it isn't).
