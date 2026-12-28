# openMerc Client

The client runs natively on Linux and Windows. Both builds use the same code
and an SDL3 backend. It draws on the graphics card (SDL_GPU,
which needs a Vulkan driver) and talks to the server in Protocol Buffers, so it needs a server built from the
same version. (The original, a 32-bit Windows program for Borland C++ 5.5 and DirectDraw, is in the `v2-legacy` tag.)

## Build folders
* `build/linux/` and `build/windows/`: the runnable games. The program is linked
  straight into them, next to the graphics, sounds and cursors; your `merc.toml` and
  `.moa` files live there too.
* `build/obj/linux/`, `build/obj/windows/`, `build/obj/test/`: the compiled pieces
  and the unit tests. Nothing to start there.

`make clean` removes the platform's build but keeps `merc.toml` and `*.moa` in its
game folder.

## Building on Linux (the default)
* Install the libraries: `sudo apt install libsdl3-dev`
* `make`: builds the runnable client in `build/linux/`
* `make run`: builds and starts it (start the server first, e.g. `make run` in `Source/Server`)

The program can also be started directly (`build/linux/openmerc`);
it switches to its own folder. The machine ID is kept in `~/.local/share/openMerc/machine_id`.

* `make install`: installs the game for the current user in
  `~/.local/share/openMerc/` with an application-menu launcher and icon (no sudo).
  Copy your `merc.toml` there to keep your account; install never overwrites it.
* `make uninstall`: removes the program, launcher and icons, but keeps
  `merc.toml`, `.moa` files and the machine ID.

The icons in `res/icons/` are `tlb.ico` (32x32) scaled up 2x/4x/8x with nearest-neighbour.

## Building for Windows (MinGW-w64 cross-compile from Linux)
* Install the compiler: `sudo apt install gcc-mingw-w64-x86-64 curl`
* `make PLATFORM=windows`: builds the runnable client in `build/windows/` (`openMerc.exe`
  with `SDL3.dll`). On first use it downloads the official SDL3 MinGW developer release
  into `deps/` and checks its SHA-256 (`make PLATFORM=windows deps` does only that).
* `make PLATFORM=windows run`: builds and starts it under Wine (`./run_wine.sh [client-dir]`, own Wine prefix)

The Windows build keeps the original's machine ID in the registry, so existing
players keep it. zlib is built from `third_party/` for both platforms.

`compat.h` maps the Borland runtime functions the code uses (`random`, `filelength`, ...)
onto standard ones. `struct pdata` is packed because Borland compiled with byte packing
and the `.moa` account files store it raw; the `static_assert`s in `client.h` keep the
`.moa` files compatible, and the same file works on both platforms. `merc.toml` is plain
text; a `merc.dat` from the Borland client is read once when there is no `merc.toml`.

## Source layout
The sources are in `src/`, one folder per part of the client; includes are written
from `src/` (`#include "gfx/render.h"`):

| Folder | What is in it |
|---|---|
| `src/core/` | `common.h` (game constants and structs, the server address), `client.h` (the client-wide declarations: `pdata`, `key`, the shared state), `compat.h` (the Borland runtime) |
| `src/app/` | `main.cpp` and `cmdline.cpp` (start-up, the options), `events.cpp` and `screen.h` (keys and mouse go to the setup screen or the game), `settings.cpp` (`merc.toml`, `.moa` files), `window_store.cpp` (`layout.toml`), `setup_screen.cpp`, `setup_form.h` and `setup_view.cpp` (the setup screen: what it does, where things are, its picture), `races.cpp` |
| `src/game/` | the game: `world_copy.cpp` and `client_map.h` (what the server has told), `frame_loop.cpp` (a frame's steps), `frame_view.cpp` and `draw_list.cpp` (what it shows), `interp.cpp` (smooth movement between two ticks), `light_scene.cpp` (sun and lamps), `art_forms.cpp` (what a picture is to the light), `mirror.cpp`, `sway.h` (plants in the wind), `game_screen.cpp` (keys and the wheel), `chat.cpp`, `known_names.cpp`, `stat_sheet.cpp`, `layout.cpp` (where each window and panel sits) and `layout_view.cpp` (their pictures), `windows.cpp` (moving, closing and locking windows), the panels (`stats`, `inventory`, `spells`, `shop`, `purse`, `autowalk`, `buttons`, `quest_log`, `quest_page`, each with its `*_view.cpp` drawing), `minimap_view.cpp`, `item_tip.cpp` (what is said about an item), `world_mouse.cpp` (clicks on the world), weather and spell pictures (`weather_layer`, `zone_weather.h`, `spell_fx.h`) |
| `src/gfx/` | `render.h` (what the game draws through), `gpu_renderer.cpp` (the renderer: SDL_GPU, shaders in `shaders/`) and its parts: `gpu_pipelines.cpp`, `gpu_textures.cpp` (loading the graphics), `quad_batch.cpp`, `shadow_pictures.cpp` (where shadows fall), `spell_pictures.cpp` |
| `src/net/` | `connection.cpp` (connecting and logging in), `server_packets.cpp` (applying the server's messages to the world copy), `told_sprites.cpp` (the server's sprites as this client's own), `commands.cpp` (what the client sends) |
| `src/platform/` | the OS layer (below) and `keys.h` (key codes) |

`res/` holds the files that go into the game folder or the Windows exe: cursors, icons,
the setup screen background, `merc.rc`/`merc.rh`/`tlb.ico` (the exe's icon and version)
and the Linux `.desktop` template.

## Display
The game draws a frame into a canvas that is as big as the window divided by a whole-number
scale (so the pixel art stays sharp: 1x on a 1080p or 1440p screen, 2x on 4K; the smallest canvas
is 1024x768) and presents it once per frame. The setup screen (800x600) starts in a window; the
game goes borderless fullscreen after login; **Alt+Enter** toggles a resizable window.

The world fills the whole canvas and shows everything the server sends. The mouse wheel over it zooms: half size, 1x,
2x or 3x. The interface is a set of
floating windows drawn from the original frame's stone and gold lines:

- **Stats** (Attributes, Skills and Spells with a Base and a Mod column; the lists grow as skills are
  learned), **Map** (the isometric minimap at twice the size, with the Autowalk compass in its
  corners), **Spells** (the active spells, each with a bar and the time left), **Character** (the
  equipment in a column on each side of a larger portrait, the vitals and values), **Backpack** (all
  40 slots and the purse: a pile of gold and one of silver; clicking one opens a window to take an
  amount onto the cursor), **Hotkeys** (the twelve skill and spell buttons, flowing into one row, a
  grid or one column as wide as you make the window), **Chat** and **Quests** (the quests you have
  taken; closed until you open it).
- The **Menu** window has a row for each kind of button: Game Menus (one for each window), Character
  Speed, Hide (Walls, Trees, Names, Health) and Exit. An open window, the speed in use and what is
  hidden are lit. Walls (with pillars and arches) and trees are lowered in front of your character,
  not behind it. When you have left the game only Exit stays; it closes the client.
- Every window but the Menu can be closed, rolled up to its title bar, locked and dragged by its
  title; the corner resizes it. Where windows are, and which are closed or rolled up, is kept in
  `layout.toml`. Delete that file to put every window back.
- Rest the mouse on an item, in a window or on the ground, and a box says what it is, what it needs and how it
  compares with what you wear.
- A click that starts on a window or panel never walks the character, even if the button moves or
  closes the window before you let go.

`src/game/layout.cpp` places the windows (`layout_modern`); the draw code and the hit tests work
relative to them.

| Key | What it does |
|---|---|
| F1, F2, F3 | fast, normal, slow |
| F4, F6, F7, F8 | hide or show the health in percent, the walls, the names, the trees |
| F9 | save a picture of the screen |
| F10 | change the brightness |
| F11 | the versions of client and server |
| F12 | leave the game |
| Shift or Ctrl + F1 to F12 | the twelve buttons of the Hotkeys window |
| Esc | stop what the character is doing, close the shop, the quest page and the chat line |
| Page Up, Page Down | scroll the chat |
| Alt + Enter | window or fullscreen |

## Platform layer
Everything OS-specific goes through four interfaces in `src/platform/`: `platform.h` (window, display,
input, timing, threads, message boxes, file dialogs), `sound.h`, `socket.h` (the connection) and
`system.h` (the single-instance check and the machine ID).
* `platform_sdl.cpp`: window, display, input (translated to Windows VK codes, which the
  game logic uses), cursors (the original `.cur` files), dialogs, clipboard
* `sound_sdl.cpp`: sound effects
* `net_win32.cpp`, `sys_win32.cpp` (Windows) / `net_posix.cpp`, `sys_posix.cpp` (Linux):
  networking, single-instance check, machine ID

Only the `*_win32.cpp` files include `<windows.h>`. Messages are Protocol Buffers
(`Source/Common/proto/merc.proto`), framed by `Source/Common/envelope.h`.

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

A package is all a player needs: the pictures are in its folder `sprites/`, a copy of `Resources/Sprites`. A client that
runs in this source tree reads `Resources/Sprites` itself, so a picture you changed or added is in the game at its next
start; `-d .` makes it read its own copy as a player's does.

Both hold the game files, `PLAYERS.txt` (how to start it, the server, `-h`/`-p`) and the licences
(Mercenaries of Astonia, SDL3), and never your own `merc.toml` or `.moa` files. Attach them to a
GitHub Release or share them however you like.

Players can still pick another server when starting the client, without rebuilding:
`openmerc -h <host> -p <port>` (on Windows: `openMerc.exe -h <host> -p <port>`, e.g. in a
shortcut). A second client at the same time is allowed only for a server on 127.0.0.1.


## Tests
`make test` (any `PLATFORM`; builds natively) runs the unit tests in `tests/` (doctest from
`../third_party/doctest`): packet field helpers, the Borland `random()`, `merc.toml` and `.moa`
saving/loading (including the Borland byte layout), the setup screen's Name rule, and the
server packet parser (`server_packets.cpp`, linked as it is: what a broken server sends is rejected).
It also checks the code style (`Source/.clang-format`, the same as the server's; `make format`
fixes it), the licence banners, that the generated shaders and protocol code are up to date and that the code has
nothing `tests/bans.toml` forbids. With MinGW-w64 installed it builds the Windows program too.

`make test` also runs the picture tests (`make check-picture`, `tests/picture/`): the client's own
renderer and SDL platform on a screen that isn't there, with Mesa's software Vulkan (package
`mesa-vulkan-drivers`), so neither a display nor a graphics card is needed. Each case draws small
pictures of its own, reads the result back and says what must be where. The finished program is
started once the same way.

`make bench` (`tests/bench/`, not part of `make test`) says how long whole frames take: places of the
shipped map in several weathers, on the graphics card, or with `SOFTWARE=1` on Mesa's software Vulkan.
`PICTURES=FOLDER` also saves a frame of each, the same in every run, to compare two versions by.

A whole session recorded from a real server (`tests/session/`) is taken in from the login to the
goodbye by one of the unit tests.

`make fuzz` (Linux, needs clang; not part of `make test`) runs libFuzzer over what the server
sends (`tests/fuzz/fuzz_packets.cpp`): each input is parsed as one tick by the client's own
packet code and drawn, in a build with AddressSanitizer and UndefinedBehaviorSanitizer
(`build/obj/fuzz`, never `build/linux`). `FUZZ_TIME` (seconds, default 600) and `FUZZ_JOBS`
(default 8) set the run; the seeds are the ticks of the recorded session
(`tests/fuzz/make_seeds.py`; `FUZZ_CAPTURE=` takes another capture) plus one filled-in message of
every kind. Crashes and hangs land in `build/obj/fuzz/crash/`; `cd build/obj/fuzz && ./fuzz_packets FILE`
replays one. The harness stubs the network and the machine ID, so a run touches nothing outside
`build/obj/fuzz`.
`make fuzz-check` replays `tests/fuzz/regressions/` (one input per bug the fuzzer found, named
after it) through the fuzz build, a second time from a long game folder path: none may crash or
hang. `make test` runs it too when clang is installed (and says so when it isn't).

`make test-deep` (needs clang) is for before a push: the unit and picture tests under AddressSanitizer and
UndefinedBehaviorSanitizer, then two minutes of `make fuzz`.

## Credit and licence

The client is part of [openMerc](../../README.MD), which is based on the Mercenaries of Astonia engine by Daniel
Brockhaus ([brockhaus.org](https://brockhaus.org)) and was modernized as openMerc by Dylan Yaga. If you use it, please
credit both. Non-commercial use only, as [the original licence](../Server/LICENSE.MD) asks.
