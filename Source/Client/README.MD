# openMerc Client

## Building (MinGW-w64 gcc)
The client is a 64-bit Windows program, cross-compiled from Linux with MinGW-w64.
It previously built as a 32-bit program with Borland C++ 5.5 (see the `v2-legacy` tag).

* Install the compiler: `sudo apt install gcc-mingw-w64-x86-64`
* `make`: builds `build/openMerc.exe` (statically linked; zlib and libpng are built from `third_party/`)
* `make package`: assembles a runnable client in `build/openMerc/` (graphics, sounds, DLLs from `Resources/`)
* `make run`: packages and starts it under Wine (start the server first, e.g. `make run` in `Source/Server`)

`compat.h` maps the Borland runtime functions the code uses (`random`, `findfirst`, `getdisk`, ...)
onto MSVCRT ones. `struct pdata` is packed because Borland compiled with byte packing and
`merc.dat` stores it raw; the `_Static_assert`s in `inter.h` keep `merc.dat` compatible.

## Display
The game draws each frame in memory (800x600, RGB565) and presents it once per frame
through the platform layer (`platform.h`, Windows backend `platform_win32.c`, GDI).
It starts borderless fullscreen, scaled to fit with black bars; **Alt+Enter** toggles a
resizable window. DirectDraw is no longer used.

## Platform layer
Everything OS-specific goes through `platform.h`: window, display, input, timing,
networking, threads, message boxes, the machine ID and the setup screen.
Windows backend: `platform_win32.c`, `setup_win32.c` (the Game Setup dialog) and
`sound_win32.c` (DirectSound); only these three include `<windows.h>`.
Packet fields are read and written with the helpers in `proto.h` (little-endian,
unaligned), never by pointer casts.

## Running on Linux
`./run_wine.sh [client-dir]` runs the client under Wine with its own prefix and Wine's built-in DirectDraw.

## Setting IP
The IP address for the server must be changed in two places:
* `main.c` in  the function: `WinMain` - `strcmp(host_addr,"127.0.0.1")`
* `common.h` - `#define MHOST  "127.0.0.1"`


# Enable Sprite Packer
* `common.h` - uncomment `//#define DOCONVERT  // enable sprite packer`

This will take graphics from the `gfx` folder and make the packed `.dat` and `.idx` files
`TODO:` Check to see if it needs ALL graphics, or can append/replace.
