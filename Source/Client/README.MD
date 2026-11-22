# openMerc Client

The client runs natively on Linux and Windows. Both builds use the same code
and an SDL3 backend. It previously built as a 32-bit Windows program with
Borland C++ 5.5 and DirectDraw (see the `v2-legacy` tag).

## Building on Linux
* Install the libraries: `sudo apt install libsdl3-dev`
* `make PLATFORM=linux`: builds `build/linux/openmerc`
* `make PLATFORM=linux package`: assembles a runnable client in `build/linux/openMerc/`
* `make PLATFORM=linux run`: packages and starts it (start the server first, e.g. `make run` in `Source/Server`)

The packaged program can also be started directly (`build/linux/openMerc/openmerc`);
it switches to its own folder. The machine ID is kept in `~/.local/share/openMerc/machine_id`.

* `make PLATFORM=linux install`: installs the game for the current user in
  `~/.local/share/openMerc/` with an application-menu launcher and icon (no sudo).
  Copy your `merc.dat` there to keep your account; install never overwrites it.
* `make PLATFORM=linux uninstall`: removes the program, launcher and icons, but keeps
  `merc.dat`, `.moa` files and the machine ID.

The icons in `res/icons/` are `tlb.ico` (32x32) scaled up 2x/4x/8x with nearest-neighbour.

## Building for Windows (MinGW-w64 cross-compile from Linux)
* Install the compiler: `sudo apt install gcc-mingw-w64-x86-64 curl`
* `make`: builds `build/openMerc.exe`. On first use it downloads the official SDL3
  MinGW developer release into `deps/` and checks its SHA-256 (`make deps` does only that).
* `make package`: assembles a runnable client in `build/openMerc/`, with `SDL3.dll`
* `make run`: packages and starts it under Wine (`./run_wine.sh [client-dir]`, own Wine prefix)

The Windows build keeps the original's machine ID in the registry, so existing
players keep it. zlib and libpng are built from `third_party/` for both platforms.

`compat.h` maps the Borland runtime functions the code uses (`random`, `findfirst`, ...)
onto standard ones. `struct pdata` is packed because Borland compiled with byte packing
and `merc.dat` stores it raw; the `_Static_assert`s in `inter.h` keep `merc.dat`
compatible, and the same file works on both platforms.

## Display
The game draws each frame in memory (800x600, RGB565) and presents it once per frame
through the platform layer. The setup screen starts in a window, the game goes
borderless fullscreen after login, scaled to fit with black bars; **Alt+Enter**
toggles a resizable window.

## Platform layer
Everything OS-specific goes through `platform.h`: window, display, input, timing,
networking, threads, message boxes, file dialogs and the machine ID.
* `platform_sdl.c`: window, display, input (translated to Windows VK codes, which the
  game logic uses), cursors (the original `.cur` files), dialogs, clipboard
* `sound_sdl.c`: sound effects
* `net_win32.c`, `sys_win32.c` (Windows) / `net_posix.c`, `sys_posix.c` (Linux):
  networking, single-instance check, machine ID, system info

Only the `*_win32.c` files include `<windows.h>`. Packet fields are read and written
with the helpers in `proto.h` (little-endian, unaligned), never by pointer casts.

## Setting IP
The IP address for the server must be changed in two places:
* `main.c` in the function `game_main` - `strcmp(host_addr,"127.0.0.1")`
* `common.h` - `#define MHOST  "127.0.0.1"`


# Enable Sprite Packer
* `common.h` - uncomment `//#define DOCONVERT  // enable sprite packer`

This will take graphics from the `gfx` folder and make the packed `.dat` and `.idx` files
`TODO:` Check to see if it needs ALL graphics, or can append/replace.

## Tests
`make test` (any `PLATFORM`; builds natively) runs the unit tests in `tests/` (doctest from
`../third_party/doctest`): packet field helpers, the Borland `random()`, `merc.dat` and `.moa`
saving/loading (including the Borland byte layout), and the setup screen's Name rule.

