# openMerc client build (replaces Borland C++ 5.5). Both platforms use the
# SDL3 backend (platform_sdl.c, sound_sdl.c).
#
# Windows (default): MinGW-w64 gcc cross-compile
#   make deps       download the official SDL3 MinGW developer release into
#                   deps/ (pinned version, SHA-256 checked); `make` does this
#                   by itself when needed
#   make            build build/openMerc.exe (64-bit, needs SDL3.dll beside it)
#   make package    assemble a runnable client in build/openMerc/ (with SDL3.dll)
#   make run        package, then run it under Wine (server must be on 127.0.0.1:5555)
#   Needs: sudo apt install gcc-mingw-w64-x86-64 curl
#
# Linux: native gcc
#   make PLATFORM=linux          build build/linux/openmerc
#   make PLATFORM=linux package  assemble a runnable client in build/linux/openMerc/
#   make PLATFORM=linux run      package, then run it (server must be on 127.0.0.1:5555)
#   make PLATFORM=linux install  install for the current user, with a menu launcher
#                                (~/.local/share/openMerc/; uninstall removes it again)
#   Needs: sudo apt install libsdl3-dev
#
#   make clean      removes build/ (both platforms); deps/ is kept
#
# zlib and libpng are built from third_party/ (see third_party/README.md).

PLATFORM ?= win32
RES      = ../../Resources

# SDL3 for the Windows build: official release asset, digest as published
# by GitHub for it
SDL_VER    = 3.4.2
SDL_SHA256 = 7b8f0c5453ea68e7afc6bacb79c44b8492aa312fce712fb3be5a7b3ada393cb2
SDL_TGZ    = deps/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_URL    = https://github.com/libsdl-org/SDL/releases/download/release-$(SDL_VER)/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_ROOT   = deps/SDL3-$(SDL_VER)
SDL_DIR    = $(SDL_ROOT)/x86_64-w64-mingw32
SDL_STAMP  = $(SDL_ROOT)/.extracted

ifeq ($(PLATFORM),linux)
CC       = gcc
AR       = ar
BUILD    = build/linux
EXE      = $(BUILD)/openmerc
PKG      = $(BUILD)/openMerc
PLAT_SRCS   = platform_sdl.c sound_sdl.c net_posix.c sys_posix.c
PLAT_OBJS   =
PLAT_CFLAGS := $(shell pkg-config --cflags sdl3)
PLAT_DEPS   =
ZLIB_DEFS   = -DHAVE_UNISTD_H
LDFLAGS  =
LIBS     := $(shell pkg-config --libs sdl3) -lm
else ifeq ($(PLATFORM),win32)
TARGET  ?= x86_64-w64-mingw32
CC       = $(TARGET)-gcc
AR       = $(TARGET)-ar
WINDRES  = $(TARGET)-windres
BUILD    = build
EXE      = $(BUILD)/openMerc.exe
PKG      = $(BUILD)/openMerc
PLAT_SRCS   = platform_sdl.c sound_sdl.c net_win32.c sys_win32.c
PLAT_OBJS   = $(BUILD)/merc.res.o       # icon and version info
PLAT_CFLAGS = -I$(SDL_DIR)/include
PLAT_DEPS   = $(SDL_STAMP)
ZLIB_DEFS   =
# SDL3 is a DLL; everything else (libgcc, zlib, libpng) is linked statically
LDFLAGS  = -mwindows -static-libgcc -Wl,--stack,1048576
LIBS     = -L$(SDL_DIR)/lib -lSDL3 -lws2_32 -ladvapi32
else
$(error PLATFORM must be win32 or linux)
endif

# -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing keep the
# semantics the legacy code was written against (same set as the server).
LEGACY   = -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing
CFLAGS   = -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Wno-pointer-sign \
           -Ithird_party/zlib -Ithird_party/libpng $(PLAT_CFLAGS) $(EXTRA_CFLAGS)

SRCS     = main.c options.c dd.c engine.c inter.c socket.c conv.c setup_screen.c \
           $(PLAT_SRCS)
OBJS     = $(SRCS:%.c=$(BUILD)/%.o) $(PLAT_OBJS)
HEADERS  = compat.h common.h dd.h inter.h merc.rh platform.h proto.h keys.h sound.h setup.h

ZLIB_SRCS = adler32.c compress.c crc32.c deflate.c gzclose.c gzlib.c gzread.c \
            gzwrite.c infback.c inffast.c inflate.c inftrees.c trees.c uncompr.c zutil.c
PNG_SRCS  = png.c pngerror.c pngget.c pngmem.c pngpread.c pngread.c pngrio.c \
            pngrtran.c pngrutil.c pngset.c pngtrans.c pngwio.c pngwrite.c pngwtran.c pngwutil.c
ZLIB_OBJS = $(ZLIB_SRCS:%.c=$(BUILD)/zlib/%.o)
PNG_OBJS  = $(PNG_SRCS:%.c=$(BUILD)/libpng/%.o)
LIBZ      = $(BUILD)/libz.a
LIBPNG    = $(BUILD)/libpng.a

.PHONY: all deps package run install uninstall clean test

all: $(EXE)

$(EXE): $(OBJS) $(LIBPNG) $(LIBZ)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBPNG) $(LIBZ) $(LIBS)

$(BUILD)/%.o: %.c $(HEADERS) | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

# SDL3 MinGW developer release: download, check, unpack only what's needed
deps: $(SDL_STAMP)

$(SDL_TGZ):
	@mkdir -p $(dir $@)
	curl -fL -o $@.part $(SDL_URL)
	echo "$(SDL_SHA256)  $@.part" | sha256sum -c -
	mv $@.part $@

$(SDL_STAMP): $(SDL_TGZ)
	tar -xzf $< -C deps SDL3-$(SDL_VER)/x86_64-w64-mingw32/include \
	    SDL3-$(SDL_VER)/x86_64-w64-mingw32/lib/libSDL3.dll.a \
	    SDL3-$(SDL_VER)/x86_64-w64-mingw32/bin/SDL3.dll SDL3-$(SDL_VER)/LICENSE.txt
	touch $@

$(BUILD)/merc.res.o: merc.rc merc.rh tlb.ico
	@mkdir -p $(dir $@)
	$(WINDRES) -O coff -o $@ merc.rc

# third-party libraries: built as-is, warnings off
$(BUILD)/zlib/%.o: third_party/zlib/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w $(ZLIB_DEFS) -Ithird_party/zlib -c -o $@ $<

$(BUILD)/libpng/%.o: third_party/libpng/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w -Ithird_party/zlib -Ithird_party/libpng -DPNG_ARM_NEON_OPT=0 -c -o $@ $<

$(LIBZ): $(ZLIB_OBJS)
	$(AR) rcs $@ $^

$(LIBPNG): $(PNG_OBJS)
	$(AR) rcs $@ $^

# runnable client folder, like the old make.bat produced. Sound files are
# lower-cased (11.WAV -> 11.wav): the game asks for lower case and Linux
# file names are case-sensitive. The cursors are the original .cur files,
# read by platform_sdl.c. cp -f: replaces the program even while it runs.
package: $(EXE)
	mkdir -p $(PKG)/gfx $(PKG)/sfx $(PKG)/cursors
	cp -f $(EXE) $(PKG)/
	cp "$(RES)/Packaged Graphics/"*.dat "$(RES)/Packaged Graphics/"*.idx $(PKG)/
	for f in $(RES)/Sound/sfx/*; do \
		cp "$$f" "$(PKG)/sfx/$$(basename "$$f" | tr 'A-Z' 'a-z')"; \
	done
	cp mouse.cur res/cursor*.cur $(PKG)/cursors/
	# the setup screen's backdrop, sprite 5 (made from the website's
	# Source/Server/Web/gfx/back4.gif: blue channel, 3x3 median + 0.6 blur
	# (wrapping) against its dither, auto-levelled, x0.36, as red)
	cp res/setup_back.png $(PKG)/gfx/00005.png
ifeq ($(PLATFORM),win32)
	cp -f $(SDL_DIR)/bin/SDL3.dll $(PKG)/
	cp $(SDL_ROOT)/LICENSE.txt $(PKG)/SDL3-LICENSE.txt
	rm -f $(PKG)/ddraw.dll $(PKG)/wined3d.dll $(PKG)/libwine.dll
	# no bundled DirectDraw DLLs (left over from older packages): the client
	# no longer uses DirectDraw
endif

ifeq ($(PLATFORM),linux)
	cp res/icons/openmerc-256.png $(PKG)/openmerc.png
endif

ifeq ($(PLATFORM),linux)
run: package
	cd $(PKG) && ./openmerc

# install for the current user (no sudo): the game goes to GAMEDIR, which
# is also where the machine ID is kept; a launcher and the icon go to the
# desktop's per-user folders. The player's files (merc.dat, *.moa) are
# never copied or overwritten; uninstall leaves them too.
GAMEDIR  ?= $(HOME)/.local/share/openMerc
APPDIR   ?= $(HOME)/.local/share/applications
ICONDIR  ?= $(HOME)/.local/share/icons/hicolor
GAMEFILES = openmerc openmerc.png gx00.dat gx00.idx pnglib.dat pnglib.idx

install: package
	mkdir -p $(GAMEDIR) $(APPDIR)
	cd $(PKG) && cp -f $(GAMEFILES) $(GAMEDIR)/
	cp -rf $(PKG)/sfx $(PKG)/cursors $(PKG)/gfx $(GAMEDIR)/
	sed 's|@GAMEDIR@|$(GAMEDIR)|g' openmerc.desktop.in > $(APPDIR)/openmerc.desktop
	for s in 32 64 128 256; do \
		mkdir -p $(ICONDIR)/$${s}x$${s}/apps; \
		cp res/icons/openmerc-$$s.png $(ICONDIR)/$${s}x$${s}/apps/openmerc.png; \
	done
	-update-desktop-database $(APPDIR) 2>/dev/null
	@echo "Installed to $(GAMEDIR); start it from the application menu (openMerc)."
	@test -f $(GAMEDIR)/merc.dat || echo "No merc.dat in $(GAMEDIR) yet: copy yours there to keep your account."

uninstall:
	cd $(GAMEDIR) && rm -f $(GAMEFILES)
	cd $(GAMEDIR) && rm -rf sfx cursors gfx
	rm -f $(APPDIR)/openmerc.desktop
	for s in 32 64 128 256; do rm -f $(ICONDIR)/$${s}x$${s}/apps/openmerc.png; done
	-update-desktop-database $(APPDIR) 2>/dev/null
	@echo "Removed the program; merc.dat, *.moa and machine_id in $(GAMEDIR) are kept."
else
run: package
	./run_wine.sh $(PKG)
endif

clean:
	rm -rf $(BUILD)

# ---------------------------------------------------------------- unit tests
# make test: native, whatever PLATFORM is (the tested code is portable):
# tests/*.cpp (doctest, ../third_party/doctest) + options.c, built with the
# host compiler into build/test/
TEST_DIR = build/test

test: $(TEST_DIR)/run-tests
	$(TEST_DIR)/run-tests

$(TEST_DIR)/options.o: options.c $(HEADERS)
	@mkdir -p $(TEST_DIR)
	gcc -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Wno-pointer-sign -Wno-unused-result -o $@ -c options.c

$(TEST_DIR)/run-tests: tests/test_client.cpp $(TEST_DIR)/options.o $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -std=gnu++20 -O1 -g -Wall -I. -I../third_party/doctest -o $@ tests/test_client.cpp $(TEST_DIR)/options.o

