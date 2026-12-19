# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# openMerc client build (replaces Borland C++ 5.5). Both platforms use the
# SDL3 backend (platform_sdl.cpp, sound_sdl.cpp). The client is C++20; zlib and
# libpng (third_party/) stay C.
#
# Linux (default): native g++
#   make            build the runnable client in build/linux/
#   make run        build, then run it (connects to the built-in server, below)
#   make install    install for the current user, with a menu launcher
#                   (~/.local/share/openMerc/; make uninstall removes it again)
#   Needs: sudo apt install libsdl3-dev
#
# Windows: MinGW-w64 g++ cross-compile (64-bit; there is no 32-bit build)
#   make PLATFORM=windows        build the runnable client in build/windows/
#                                (64-bit openMerc.exe, SDL3.dll, graphics,
#                                sounds, cursors); on first use it downloads
#                                the official SDL3 MinGW developer release
#                                into deps/ (pinned version, SHA-256 checked)
#   make PLATFORM=windows deps   only that download
#   make PLATFORM=windows run    build, then run it under Wine
#   Needs: sudo apt install g++-mingw-w64-x86-64 curl
#
#   make clean      removes this platform's build, but keeps merc.toml, layout.toml (and an old merc.dat) and
#                   *.moa in its game folder; deps/ is kept
#   make test       the unit tests (native, whatever PLATFORM is), the code
#                   style and the screen replay (tests/screens/)
#   make dist       a package for players in dist/: the game folder without
#                   your merc.toml/.moa files, PLAYERS.txt and the licences;
#                   Linux: .tar.gz with libSDL3 bundled, Windows: .zip.
#                   Use it with SERVER=..., e.g.
#                   make dist SERVER=play.example.org
#                   make dist PLATFORM=windows SERVER=play.example.org
#
# The server the client connects to is built in (there is no main server:
# each operator builds the client for theirs):
#   make SERVER=play.example.org         (port 5555)
#   make SERVER=play.example.org:5556
#   default 127.0.0.1:5555; works with PLATFORM=windows too. Players can still
#   override it: openmerc -h <host> -p <port>.
#
# Layout: build/linux/ and build/windows/ are the games (start the program
# there); build/obj/<platform>/ holds the compiled pieces, build/obj/test/
# the unit tests. `make package` is the same as `make`.
#
# zlib and libpng are built from third_party/ (see third_party/README.md).

PLATFORM ?= linux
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
CXX      = g++
AR       = ar
PLAT     = linux
EXE_NAME = openmerc
PLAT_SRCS   = src/platform/main_sdl.cpp src/platform/platform_sdl.cpp src/platform/sound_sdl.cpp src/platform/net_posix.cpp src/platform/sys_posix.cpp
PLAT_OBJS   =
PLAT_CFLAGS := $(shell pkg-config --cflags sdl3)
PLAT_DEPS   =
ZLIB_DEFS   = -DHAVE_UNISTD_H
# the program looks for libSDL3.so.0 in its own folder first (make dist puts
# one there), then where the system keeps it
LDFLAGS  = -Wl,-rpath,'$$ORIGIN' -static-libstdc++ -static-libgcc
LIBS     := $(shell pkg-config --libs sdl3) -lm
else ifeq ($(PLATFORM),windows)
TARGET  ?= x86_64-w64-mingw32
CC       = $(TARGET)-gcc
CXX      = $(TARGET)-g++
AR       = $(TARGET)-ar
WINDRES  = $(TARGET)-windres
PLAT     = windows
EXE_NAME = openMerc.exe
PLAT_SRCS   = src/platform/main_sdl.cpp src/platform/platform_sdl.cpp src/platform/sound_sdl.cpp src/platform/net_win32.cpp src/platform/sys_win32.cpp
PLAT_OBJS   = $(BUILD)/merc.res.o       # icon and version info
PLAT_CFLAGS = -I$(SDL_DIR)/include -DNOMINMAX # <windows.h> must not define min/max macros
PLAT_DEPS   = $(SDL_STAMP)
ZLIB_DEFS   =
# SDL3 is a DLL; everything else (libgcc, libstdc++, zlib, libpng) is linked statically
LDFLAGS  = -mwindows -static-libstdc++ -static-libgcc -Wl,--stack,1048576
LIBS     = -L$(SDL_DIR)/lib -lSDL3 -lws2_32 -ladvapi32
else
$(error PLATFORM must be linux (the default) or windows)
endif

# the compiled pieces, and the runnable game (the program is linked into it)
BUILD    = build/obj/$(PLAT)
PKG      = build/$(PLAT)
EXE      = $(PKG)/$(EXE_NAME)

# -fwrapv -fno-strict-aliasing keep the semantics the legacy code was written
# against (as in the server). CFLAGS are the C++ compiler's flags (the name and
# EXTRA_CFLAGS, the variant builds' extra flags, stayed from the C client).
LEGACY   = -std=gnu++20 -fwrapv -fno-strict-aliasing
CFLAGS   = -O2 -g $(LEGACY) -Wall -Wformat=2 -Wwrite-strings -Wno-unknown-pragmas \
           -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib -Ithird_party/libpng $(PLAT_CFLAGS) $(EXTRA_CFLAGS)

# the sources are in src/<folder>/ (README: Source layout); includes are
# written from src/ ("gfx/render.h"). In link order.
SRCS     = src/app/main.cpp src/app/options.cpp src/gfx/render.cpp src/game/engine.cpp src/game/draw_list.cpp src/game/interp.cpp src/game/weather_layer.cpp src/game/tile_animation.cpp src/game/frame_loop.cpp src/game/logout.cpp src/game/input.cpp src/game/buttons.cpp src/game/inventory.cpp src/game/stats.cpp src/game/world_mouse.cpp src/game/shop.cpp src/game/layout.cpp src/game/purse.cpp src/game/purse_view.cpp src/game/panel.cpp \
           src/game/spells.cpp src/game/spells_view.cpp src/game/autowalk.cpp src/game/autowalk_view.cpp src/game/log_scroll.cpp src/game/log_scroll_view.cpp src/game/item_tip.cpp src/game/item_tip_view.cpp src/game/stats_view.cpp src/game/inventory_view.cpp src/game/buttons_view.cpp src/game/info_view.cpp src/game/vitals_view.cpp src/game/log_view.cpp src/game/shop_view.cpp src/game/character_view.cpp src/game/windows.cpp src/game/windows_view.cpp src/game/minimap_view.cpp src/net/connection.cpp src/net/server_packets.cpp src/net/commands.cpp src/gfx/sprite_files.cpp src/gfx/sprite_cache.cpp src/gfx/gpu_renderer.cpp src/app/setup_screen.cpp src/app/cmdline.cpp src/app/roots.cpp src/app/settings.cpp src/app/window_store.cpp $(PLAT_SRCS)

.DEFAULT_GOAL := all

# the built-in server: SERVER=host[:port] (a name or IPv4 address)
SERVER ?=
ifneq ($(SERVER),)
ifneq ($(shell printf '%s' '$(SERVER)' | grep -Ex '[A-Za-z0-9.-]{1,83}(:[0-9]{1,5})?'),$(SERVER))
$(error SERVER=$(SERVER): expected host or host:port (a name or IPv4 address))
endif
SERVER_HOST := $(firstword $(subst :, ,$(SERVER)))
SERVER_PORT := $(word 2,$(subst :, ,$(SERVER)))
SERVER_CFLAGS := -DMHOST='"$(SERVER_HOST)"' $(if $(SERVER_PORT),-DMPORT=$(SERVER_PORT))
endif
# cmdline.o is rebuilt when SERVER changes (the value is kept in a stamp file)
SERVER_STAMP = $(BUILD)/server-address
.PHONY: FORCE
$(SERVER_STAMP): FORCE
	@mkdir -p $(dir $@)
	@echo '$(SERVER)' | cmp -s - $@ || echo '$(SERVER)' > $@
$(BUILD)/app/cmdline.o: $(SERVER_STAMP)
$(BUILD)/app/cmdline.o: CFLAGS += $(SERVER_CFLAGS)
# the code both programs share (Common/): the protocol's framing, the
# generated messages and the nanopb runtime (third-party and generated files
# are built as they are, warnings off)
COMMON_OBJS = $(addprefix $(BUILD)/common/,envelope.o toml.o quote.o merc.pb.o pb_common.o pb_decode.o pb_encode.o)
OBJS     = $(SRCS:src/%.cpp=$(BUILD)/%.o) $(COMMON_OBJS) $(PLAT_OBJS)
HEADERS  = $(wildcard src/*/*.h) $(wildcard src/*/*/*.h) $(wildcard ../Common/*.h) ../Common/proto/gen/merc.pb.h

ZLIB_SRCS = adler32.c compress.c crc32.c deflate.c gzclose.c gzlib.c gzread.c \
            gzwrite.c infback.c inffast.c inflate.c inftrees.c trees.c uncompr.c zutil.c
PNG_SRCS  = png.c pngerror.c pngget.c pngmem.c pngpread.c pngread.c pngrio.c \
            pngrtran.c pngrutil.c pngset.c pngtrans.c pngwio.c pngwrite.c pngwtran.c pngwutil.c
ZLIB_OBJS = $(ZLIB_SRCS:%.c=$(BUILD)/zlib/%.o)
PNG_OBJS  = $(PNG_SRCS:%.c=$(BUILD)/libpng/%.o)
LIBZ      = $(BUILD)/libz.a
LIBPNG    = $(BUILD)/libpng.a

.PHONY: all deps package run install uninstall clean test

all: package

# relinked when the Makefile (the link flags) changes
$(EXE): $(OBJS) $(LIBPNG) $(LIBZ) Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS) $(LIBPNG) $(LIBZ) $(LIBS)

$(BUILD)/%.o: src/%.cpp $(HEADERS) | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) $(CFLAGS) -c -o $@ $<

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

$(BUILD)/merc.res.o: res/merc.rc res/merc.rh res/tlb.ico
	@mkdir -p $(dir $@)
	$(WINDRES) -O coff -I res -o $@ res/merc.rc

$(BUILD)/common/envelope.o: ../Common/envelope.cpp ../Common/envelope.h ../Common/proto/gen/merc.pb.h
	@mkdir -p $(dir $@)
	$(CXX) $(CFLAGS) -o $@ -c $<

$(BUILD)/common/toml.o: ../Common/toml.cpp ../Common/toml.h ../Common/quote.h
	@mkdir -p $(dir $@)
	$(CXX) $(CFLAGS) -o $@ -c $<

$(BUILD)/common/quote.o: ../Common/quote.cpp ../Common/quote.h
	@mkdir -p $(dir $@)
	$(CXX) $(CFLAGS) -o $@ -c $<

$(BUILD)/common/merc.pb.o: ../Common/proto/gen/merc.pb.c ../Common/proto/gen/merc.pb.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w -I../Common/third_party/nanopb -o $@ -c $<

$(BUILD)/common/%.o: ../Common/third_party/nanopb/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w -o $@ -c $<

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

# the runnable client folder, like the old make.bat produced: the program
# is linked into it, the rest copied (cp -u: only what changed). Sound
# files are lower-cased (11.WAV -> 11.wav): the game asks for lower case
# and Linux file names are case-sensitive. The cursors are the original
# .cur files, read by platform_sdl.cpp.
# gfx32/ holds the full-colour sprites (straight-alpha RGBA PNGs, one
# NNNNN.png per sprite, and the interface's stone and border pictures) for the
# GPU renderer, copied from the one folder Resources/Graphics/ (a packaging
# format comes later). The software renderer reads them too, after its own
# sprites (the setup screen's backdrop, sprite 5, is only there).
package: $(EXE)
	mkdir -p $(PKG)/gfx32 $(PKG)/sfx $(PKG)/cursors
	cp -u $(RES)/Graphics/*.png $(PKG)/gfx32/
	cp -u "$(RES)/Packaged Graphics/"*.dat "$(RES)/Packaged Graphics/"*.idx $(PKG)/
	for f in $(RES)/Sound/sfx/*; do \
		cp -u "$$f" "$(PKG)/sfx/$$(basename "$$f" | tr 'A-Z' 'a-z')"; \
	done
	cp -u res/mouse.cur res/cursor*.cur $(PKG)/cursors/
ifeq ($(PLAT),windows)
	cp -u $(SDL_DIR)/bin/SDL3.dll $(PKG)/
	cp -u $(SDL_ROOT)/LICENSE.txt $(PKG)/SDL3-LICENSE.txt
endif

ifeq ($(PLATFORM),linux)
	cp -u res/icons/openmerc-256.png $(PKG)/openmerc.png
endif

# a package for players (dist/openMerc-<platform>-<server>.tar.gz or .zip)
DIST_LABEL = $(if $(SERVER),$(subst :,-,$(SERVER)),local)
DIST_NAME  = openMerc-$(PLAT)-$(DIST_LABEL)
DIST_DIR   = dist/$(DIST_NAME)
DIST_SHOWN = $(if $(SERVER),$(SERVER_HOST) port $(or $(SERVER_PORT),5555),127.0.0.1 port 5555 (a server on the same computer))
ifeq ($(PLAT),windows)
DIST_EXE   = openMerc.exe
DIST_START = Double-click openMerc.exe (64-bit Windows 10 or 11).
DIST_LIBS  = SDL3 (SDL3.dll) is by the SDL project, zlib licence: SDL3-LICENSE.txt.
else
DIST_EXE   = ./openmerc
DIST_START = Run ./openmerc in this folder. It needs a 64-bit Linux with glibc @GLIBC@ or newer\n(`ldd --version` shows yours); SDL3 comes with it (libSDL3.so.0).
DIST_LIBS  = SDL3 (libSDL3.so.0) is by the SDL project, zlib licence: SDL3-LICENSE.txt.
endif
.PHONY: dist
dist: package
	@[ -n "$(SERVER)" ] || echo "WARNING: no SERVER=host[:port]: this package connects to 127.0.0.1, a server on the player's own computer"
	rm -rf dist/$(DIST_NAME) dist/$(DIST_NAME).tar.gz dist/$(DIST_NAME).zip
	mkdir -p $(DIST_DIR)
	@# the game folder, without the files that belong to you
	tar -C $(PKG) --exclude=./merc.toml --exclude=./merc.toml.new --exclude=./layout.toml --exclude=./layout.toml.new --exclude=./merc.dat --exclude='*.moa' -cf - . | tar -C $(DIST_DIR) -xf -
	cp ../Server/LICENSE.MD $(DIST_DIR)/LICENSE.txt
	sed -e 's|@SERVER@|$(DIST_SHOWN)|' -e 's|@START@|$(DIST_START)|' -e 's|@EXE@|$(DIST_EXE)|' \
		-e 's|@LIBS@|$(DIST_LIBS)|' res/PLAYERS.txt.in > $(DIST_DIR)/PLAYERS.txt
ifeq ($(PLAT),windows)
	sed -i 's/$$/\r/' $(DIST_DIR)/PLAYERS.txt $(DIST_DIR)/LICENSE.txt
	cd dist && python3 -m zipfile -c $(DIST_NAME).zip $(DIST_NAME)/
	@echo "Package for players: $(DIST_DIR).zip ($$(du -h $(DIST_DIR).zip | cut -f1))"
else
	@# SDL3 from this system, so players don't need it installed
	lib=$$(ldd $(EXE) | awk '/libSDL3\.so/ {print $$3}'); [ -n "$$lib" ] && cp -L "$$lib" $(DIST_DIR)/libSDL3.so.0
	@# the newest glibc the program and the bundled SDL3 ask for (SDL3 from a
	@# new distro raises it: the package runs on systems as new as this one)
	glibc=$$(cat $(DIST_DIR)/openmerc $(DIST_DIR)/libSDL3.so.0 | grep -aoE 'GLIBC_2\.[0-9]+' | sed 's/GLIBC_//' | sort -V | tail -n 1); \
		sed -i "s|@GLIBC@|$$glibc|" $(DIST_DIR)/PLAYERS.txt
	cp /usr/share/doc/libsdl3-0/copyright $(DIST_DIR)/SDL3-LICENSE.txt 2>/dev/null || \
		echo "SDL3 is under the zlib licence: https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt" > $(DIST_DIR)/SDL3-LICENSE.txt
	tar -C dist -czf $(DIST_DIR).tar.gz $(DIST_NAME)
	@echo "Package for players: $(DIST_DIR).tar.gz ($$(du -h $(DIST_DIR).tar.gz | cut -f1))"
endif

ifeq ($(PLATFORM),linux)
run: package
	cd $(PKG) && ./openmerc

# install for the current user (no sudo): the game goes to GAMEDIR, which
# is also where the machine ID is kept; a launcher and the icon go to the
# desktop's per-user folders. The player's files (merc.toml, *.moa) are
# never copied or overwritten; uninstall leaves them too.
GAMEDIR  ?= $(HOME)/.local/share/openMerc
APPDIR   ?= $(HOME)/.local/share/applications
ICONDIR  ?= $(HOME)/.local/share/icons/hicolor
GAMEFILES = openmerc openmerc.png gx00.dat gx00.idx pnglib.dat pnglib.idx

install: package
	mkdir -p $(GAMEDIR) $(APPDIR)
	cd $(PKG) && cp -f $(GAMEFILES) $(GAMEDIR)/
	cp -rf $(PKG)/sfx $(PKG)/cursors $(PKG)/gfx32 $(GAMEDIR)/
	sed 's|@GAMEDIR@|$(GAMEDIR)|g' res/openmerc.desktop.in > $(APPDIR)/openmerc.desktop
	for s in 32 64 128 256; do \
		mkdir -p $(ICONDIR)/$${s}x$${s}/apps; \
		cp res/icons/openmerc-$$s.png $(ICONDIR)/$${s}x$${s}/apps/openmerc.png; \
	done
	-update-desktop-database $(APPDIR) 2>/dev/null
	@echo "Installed to $(GAMEDIR); start it from the application menu (openMerc)."
	@test -f $(GAMEDIR)/merc.toml || echo "No merc.toml in $(GAMEDIR) yet: copy yours there to keep your account."

uninstall:
	cd $(GAMEDIR) && rm -f $(GAMEFILES)
	cd $(GAMEDIR) && rm -rf sfx cursors gfx gfx32
	rm -f $(APPDIR)/openmerc.desktop
	for s in 32 64 128 256; do rm -f $(ICONDIR)/$${s}x$${s}/apps/openmerc.png; done
	-update-desktop-database $(APPDIR) 2>/dev/null
	@echo "Removed the program; merc.toml, *.moa and machine_id in $(GAMEDIR) are kept."
else
run: package
	./run_wine.sh $(PKG)
endif

# the player's files in the game folder (merc.toml, *.moa) stay
clean:
	rm -rf $(BUILD)
	cd $(PKG) 2>/dev/null && find . -mindepth 1 -maxdepth 1 ! -name merc.toml ! -name layout.toml ! -name merc.dat ! -name '*.moa' -exec rm -rf {} + || true

# ---------------------------------------------------------------- coverage
# make coverage: what the screen replay and the unit tests reach (tests/coverage.sh)
.PHONY: coverage
coverage:
	tests/coverage.sh

# ---------------------------------------------------------------- unit tests
# make test: native, whatever PLATFORM is (the tested code is portable):
# tests/*.cpp (doctest, ../third_party/doctest) + options.cpp, cmdline.cpp and
# connection.cpp and server_packets.cpp, built with the host compiler into build/obj/test/
TEST_DIR = build/obj/test

# with clang installed, make test also replays the fuzz regressions (make
# fuzz-check: the server-packet bugs found so far, under ASan + UBSan)
HAVE_CLANG := $(shell command -v clang 2>/dev/null)
# with the MinGW cross-compiler installed, make test also builds the Windows
# program (make windows-check: into build/obj/windows-check, never
# build/windows; warnings are errors; the first run downloads SDL3 into deps/)
HAVE_MINGW := $(shell command -v x86_64-w64-mingw32-g++ 2>/dev/null)
test: $(TEST_DIR)/run-tests check-format check-headers check-proto check-ratchet check-screens $(if $(HAVE_CLANG),fuzz-check,fuzz-check-skipped) \
      $(if $(HAVE_MINGW),windows-check,windows-check-skipped)
	$(TEST_DIR)/run-tests
# the variables left outside an object may only fall (tests/ratchet.sh; the
# Linux objects, whatever PLATFORM is)
.PHONY: check-headers
check-headers:
	@python3 -I ../tools/headers.py --check && echo "check-headers: OK"

# the protocol's generated files (Common/proto/gen/) are committed; `make proto`
# regenerates them from merc.proto (needs python3 venv + network once)
.PHONY: proto check-proto
proto:
	@../Common/proto/generate.sh
check-proto:
	@../Common/proto/generate.sh --check && echo "check-proto: OK"

.PHONY: check-ratchet
check-ratchet:
	@$(MAKE) -s PLATFORM=linux package
	@tests/ratchet.sh
.PHONY: fuzz-check-skipped windows-check windows-check-skipped
fuzz-check-skipped:
	@echo "make test: no clang, so the fuzz regressions (make fuzz-check) were skipped"
windows-check:
	@$(MAKE) -s PLATFORM=windows BUILD=build/obj/windows-check PKG=build/obj/windows-check/pkg EXTRA_CFLAGS=-Werror \
		build/obj/windows-check/pkg/openMerc.exe && echo "windows-check: the Windows program builds"
windows-check-skipped:
	@echo "make test: no x86_64-w64-mingw32-g++, so the Windows build check (make windows-check) was skipped"

# the code style (../.clang-format), with the pinned clang-format; make test
# fails on unformatted code
CLANG_FORMAT = ../tools/clang-format
FORMAT_FILES = $(shell find src tests ../Common -not -path '*/third_party/*' -not -path '*/proto/gen/*' \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) | sort)
.PHONY: format check-format
format:
	$(CLANG_FORMAT) -i $(FORMAT_FILES)
check-format:
	@$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES) && echo "check-format: OK" || \
		{ echo "check-format: run make format"; exit 1; }

$(TEST_DIR)/options.o: src/app/options.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/app/options.cpp

$(TEST_DIR)/cmdline.o: src/app/cmdline.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/app/cmdline.cpp

$(TEST_DIR)/roots.o: src/app/roots.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/app/roots.cpp

$(TEST_DIR)/settings.o: src/app/settings.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/app/settings.cpp

# ---------------------------------------------------------------- screen replay
# make check-screens: plays a recorded server session (tests/screens/) through
# the Linux client and compares a hash of every drawn frame with the
# reference: layout and renderer changes that must not change the picture
# are proven with it. tests/screens/README.md has the details.
SCREENS_DIR  = build/obj/screens
SCREENS_OBJS = $(filter-out $(BUILD)/app/main.o,$(OBJS))
.PHONY: check-screens record-screens
ifeq ($(PLATFORM),linux)
check-screens: $(SCREENS_DIR)/replay package
	tests/screens/check.sh $(SCREENS_DIR)/replay $(PKG)
record-screens: $(SCREENS_DIR)/replay package
	tests/screens/check.sh --record $(SCREENS_DIR)/replay $(PKG)

# main.cpp with its game_main renamed: replay.cpp is the entry point
$(SCREENS_DIR)/main.o: src/app/main.cpp $(HEADERS)
	@mkdir -p $(SCREENS_DIR)
	$(CXX) $(CFLAGS) -Dgame_main=client_game_main -c -o $@ $<

$(SCREENS_DIR)/replay: tests/screens/replay.cpp $(SCREENS_DIR)/main.o $(SCREENS_OBJS) $(LIBPNG) $(LIBZ)
	$(CXX) $(CFLAGS) $(LDFLAGS) -o $@ tests/screens/replay.cpp $(SCREENS_DIR)/main.o $(SCREENS_OBJS) $(LIBPNG) $(LIBZ) $(LIBS)
else
check-screens record-screens:
	$(MAKE) PLATFORM=linux $@
endif

# ---------------------------------------------------------------- fuzzing
# make fuzz: libFuzzer over what the server sends (tests/fuzz/fuzz_packets.cpp):
# the client built with clang, ASan + UBSan into build/obj/fuzz (never into
# build/linux), its FuzzSystem's exit a jump back to the harness, main_sdl.o
# left out (libFuzzer has its own main); the graphics come from build/linux.
# Runs FUZZ_TIME seconds on FUZZ_JOBS processes; seeds from the ticks of
# FUZZ_CAPTURE (default the screen replay's session); the corpus grows in
# build/obj/fuzz/corpus, crashes land in build/obj/fuzz/crash/ (replay one:
# build/obj/fuzz/fuzz_packets FILE, from build/obj/fuzz: that prints the
# file:line; the run itself doesn't symbolize: a job symbolizing a report
# under load was caught by the hang alarm mid-report and deadlocked).
FUZZ_DIR      = build/obj/fuzz
FUZZ_SAN      = -fsanitize=address,undefined -fno-omit-frame-pointer
FUZZ_OBJS     = $(filter-out $(BUILD)/platform/main_sdl.o,$(OBJS))
FUZZ_TIME    ?= 600
FUZZ_JOBS    ?= 8
FUZZ_CAPTURE ?= tests/screens/capture.bin
.PHONY: fuzz fuzz-bin fuzz-check
ifeq ($(PLATFORM),linux)
fuzz-bin: package
	$(MAKE) $(FUZZ_DIR)/fuzz_packets BUILD=$(FUZZ_DIR) PKG=$(FUZZ_DIR)/pkg CC=clang CXX=clang++ FUZZ_BUILD=1 \
		EXTRA_CFLAGS="-fsanitize=fuzzer-no-link $(FUZZ_SAN)"
$(FUZZ_DIR)/fuzz_packets: tests/fuzz/fuzz_packets.cpp $(FUZZ_OBJS) $(LIBPNG) $(LIBZ)
	$(CXX) $(CFLAGS) -fsanitize=fuzzer -DMERC_CLIENT_DIR='"$(CURDIR)"' -o $@ $< $(FUZZ_OBJS) $(LIBPNG) $(LIBZ) $(LIBS)
fuzz: fuzz-bin
	@mkdir -p $(FUZZ_DIR)/corpus $(FUZZ_DIR)/crash
	python3 tests/fuzz/make_seeds.py $(FUZZ_CAPTURE) $(FUZZ_DIR)/seeds
	cd $(FUZZ_DIR) && UBSAN_OPTIONS=halt_on_error=1:symbolize=0 ASAN_OPTIONS=detect_leaks=0:symbolize=0 \
		./fuzz_packets -fork=$(FUZZ_JOBS) -ignore_crashes=1 -max_len=4096 -rss_limit_mb=4096 \
		-max_total_time=$(FUZZ_TIME) -timeout=10 -artifact_prefix=crash/ corpus seeds
# make fuzz-check: every input in tests/fuzz/regressions/ (one per bug the
# fuzzer found, named after it) once through the fuzz build: none may crash
# or hang
# (twice: the second time the graphics come through a symlink with a long
# name, as from a deep install folder: the sprite file names must fit)
FUZZ_LONG_GAME = $(FUZZ_DIR)/a-game-folder-with-a-long-name-as-players-unpack-it-into-their-downloads
fuzz-check: fuzz-bin
	cd $(FUZZ_DIR) && UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 ASAN_OPTIONS=detect_leaks=0 \
		./fuzz_packets -timeout=30 $(CURDIR)/tests/fuzz/regressions/*
	ln -sfn $(CURDIR)/$(PKG) $(FUZZ_LONG_GAME)
	cd $(FUZZ_DIR) && FUZZ_GAME=$(CURDIR)/$(FUZZ_LONG_GAME) UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
		ASAN_OPTIONS=detect_leaks=0 ./fuzz_packets -timeout=30 $(CURDIR)/tests/fuzz/regressions/*
else
fuzz fuzz-bin fuzz-check:
	$(MAKE) PLATFORM=linux $@
endif

# ---------------------------------------------------------------- test-deep
# make test-deep: before a push or a milestone (like the server's
# test-deep). The unit tests and the screen replay (all three layouts,
# compared with the references) built with ASan + UBSan into build/obj/san*
# and build/san (never build/linux), halting at the first report; then
# DEEP_FUZZ seconds of make fuzz, which fails on a new file in
# build/obj/fuzz/crash/ (its output: build/obj/fuzz/deep.log).
SAN_DIR    = build/obj/san
SAN_FLAGS  = -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
SAN_ENV    = ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
DEEP_FUZZ ?= 120
.PHONY: test-deep
ifeq ($(PLATFORM),linux)
test-deep:
	$(MAKE) BUILD=$(SAN_DIR) PKG=build/san SCREENS_DIR=$(SAN_DIR)-screens TEST_DIR=$(SAN_DIR)-test \
		EXTRA_CFLAGS="$(SAN_FLAGS)" LDFLAGS="-Wl,-rpath,'\$$ORIGIN' $(SAN_FLAGS)" \
		$(SAN_DIR)-screens/replay package $(SAN_DIR)-test/run-tests
	$(SAN_ENV) $(SAN_DIR)-test/run-tests
	$(SAN_ENV) tests/screens/check.sh $(SAN_DIR)-screens/replay build/san
	@mkdir -p $(FUZZ_DIR)/crash
	@before=$$(ls $(FUZZ_DIR)/crash | wc -l); \
	$(MAKE) fuzz FUZZ_TIME=$(DEEP_FUZZ) > $(FUZZ_DIR)/deep.log 2>&1 || \
		{ echo "test-deep: make fuzz failed:" >&2; tail -20 $(FUZZ_DIR)/deep.log >&2; exit 1; }; \
	after=$$(ls $(FUZZ_DIR)/crash | wc -l); \
	if [ $$after -ne $$before ]; then \
		echo "test-deep: fuzz: $$((after - before)) new crash file(s) in $(FUZZ_DIR)/crash" >&2; exit 1; fi; \
	echo "test-deep: fuzz: $(DEEP_FUZZ) s, no crash"
	@echo "test-deep: all passed"
else
test-deep:
	$(MAKE) PLATFORM=linux $@
endif

$(TEST_DIR)/layout.o: src/game/layout.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/layout.cpp

$(TEST_DIR)/spells.o: src/game/spells.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/spells.cpp

$(TEST_DIR)/spells_view.o: src/game/spells_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/spells_view.cpp

$(TEST_DIR)/autowalk.o: src/game/autowalk.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/autowalk.cpp

$(TEST_DIR)/autowalk_view.o: src/game/autowalk_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/autowalk_view.cpp

$(TEST_DIR)/frame_loop.o: src/game/frame_loop.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/frame_loop.cpp

$(TEST_DIR)/logout.o: src/game/logout.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/logout.cpp

$(TEST_DIR)/tile_animation.o: src/game/tile_animation.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/tile_animation.cpp

$(TEST_DIR)/draw_list.o: src/game/draw_list.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/draw_list.cpp

$(TEST_DIR)/interp.o: src/game/interp.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/interp.cpp

$(TEST_DIR)/weather_layer.o: src/game/weather_layer.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/weather_layer.cpp

$(TEST_DIR)/log_scroll.o: src/game/log_scroll.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/log_scroll.cpp

$(TEST_DIR)/log_scroll_view.o: src/game/log_scroll_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/log_scroll_view.cpp

$(TEST_DIR)/item_tip.o: src/game/item_tip.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/item_tip.cpp

$(TEST_DIR)/item_tip_view.o: src/game/item_tip_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/item_tip_view.cpp

$(TEST_DIR)/stats_view.o: src/game/stats_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/stats_view.cpp

$(TEST_DIR)/inventory_view.o: src/game/inventory_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/inventory_view.cpp

$(TEST_DIR)/buttons_view.o: src/game/buttons_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/buttons_view.cpp

$(TEST_DIR)/info_view.o: src/game/info_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/info_view.cpp

$(TEST_DIR)/vitals_view.o: src/game/vitals_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/vitals_view.cpp

$(TEST_DIR)/log_view.o: src/game/log_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/log_view.cpp

$(TEST_DIR)/shop_view.o: src/game/shop_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/shop_view.cpp

$(TEST_DIR)/windows.o: src/game/windows.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/windows.cpp

$(TEST_DIR)/windows_view.o: src/game/windows_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/windows_view.cpp

$(TEST_DIR)/minimap_view.o: src/game/minimap_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/minimap_view.cpp

$(TEST_DIR)/window_store.o: src/app/window_store.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/app/window_store.cpp

$(TEST_DIR)/character_view.o: src/game/character_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/character_view.cpp

$(TEST_DIR)/purse.o: src/game/purse.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/purse.cpp

$(TEST_DIR)/input.o: src/game/input.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/input.cpp

$(TEST_DIR)/buttons.o: src/game/buttons.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/buttons.cpp

$(TEST_DIR)/inventory.o: src/game/inventory.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/inventory.cpp

$(TEST_DIR)/stats.o: src/game/stats.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/stats.cpp

$(TEST_DIR)/world_mouse.o: src/game/world_mouse.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/world_mouse.cpp

$(TEST_DIR)/shop.o: src/game/shop.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/shop.cpp

$(TEST_DIR)/purse_view.o: src/game/purse_view.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/purse_view.cpp

$(TEST_DIR)/panel.o: src/game/panel.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/game/panel.cpp

$(TEST_DIR)/commands.o: src/net/commands.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/net/commands.cpp

$(TEST_DIR)/connection.o: src/net/connection.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/net/connection.cpp

$(TEST_DIR)/server_packets.o: src/net/server_packets.cpp $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib $(EXTRA_CFLAGS) -o $@ -c src/net/server_packets.cpp

$(TEST_DIR)/run-tests: tests/test_client.cpp tests/test_protocol.cpp tests/test_interface.cpp tests/test_input.cpp tests/test_frame_loop.cpp tests/test_tile_animation.cpp tests/test_draw_list.cpp tests/test_interp.cpp tests/test_weather_layer.cpp tests/test_wind_drift.cpp tests/test_item_tip.cpp tests/interface_doubles.h tests/null_platform.h tests/null_renderer.h $(TEST_DIR)/options.o $(TEST_DIR)/cmdline.o $(TEST_DIR)/roots.o $(TEST_DIR)/settings.o $(TEST_DIR)/connection.o $(TEST_DIR)/server_packets.o $(TEST_DIR)/frame_loop.o $(TEST_DIR)/tile_animation.o $(TEST_DIR)/draw_list.o $(TEST_DIR)/interp.o $(TEST_DIR)/weather_layer.o $(TEST_DIR)/logout.o $(TEST_DIR)/layout.o $(TEST_DIR)/spells.o $(TEST_DIR)/spells_view.o $(TEST_DIR)/autowalk.o $(TEST_DIR)/autowalk_view.o $(TEST_DIR)/log_scroll.o $(TEST_DIR)/log_scroll_view.o $(TEST_DIR)/item_tip.o $(TEST_DIR)/item_tip_view.o $(TEST_DIR)/purse.o $(TEST_DIR)/purse_view.o $(TEST_DIR)/panel.o $(TEST_DIR)/stats_view.o $(TEST_DIR)/inventory_view.o $(TEST_DIR)/buttons_view.o $(TEST_DIR)/info_view.o $(TEST_DIR)/vitals_view.o $(TEST_DIR)/log_view.o $(TEST_DIR)/shop_view.o $(TEST_DIR)/character_view.o $(TEST_DIR)/window_store.o $(TEST_DIR)/windows.o $(TEST_DIR)/windows_view.o $(TEST_DIR)/minimap_view.o $(TEST_DIR)/commands.o $(TEST_DIR)/input.o $(TEST_DIR)/buttons.o $(TEST_DIR)/inventory.o $(TEST_DIR)/stats.o $(TEST_DIR)/world_mouse.o $(TEST_DIR)/shop.o $(COMMON_OBJS) $(HEADERS)
	@mkdir -p $(TEST_DIR)
	g++ -std=gnu++20 -O1 -g -Wall -Isrc -I.. -isystem ../Common/third_party/nanopb -Ithird_party/zlib -I../third_party/doctest $(EXTRA_CFLAGS) -o $@ tests/test_client.cpp tests/test_protocol.cpp tests/test_interface.cpp tests/test_input.cpp tests/test_frame_loop.cpp tests/test_tile_animation.cpp tests/test_draw_list.cpp tests/test_interp.cpp tests/test_weather_layer.cpp tests/test_wind_drift.cpp tests/test_item_tip.cpp \
		$(TEST_DIR)/frame_loop.o $(TEST_DIR)/tile_animation.o $(TEST_DIR)/draw_list.o $(TEST_DIR)/interp.o $(TEST_DIR)/weather_layer.o $(TEST_DIR)/logout.o $(TEST_DIR)/layout.o $(TEST_DIR)/spells.o $(TEST_DIR)/spells_view.o $(TEST_DIR)/autowalk.o $(TEST_DIR)/autowalk_view.o $(TEST_DIR)/log_scroll.o $(TEST_DIR)/log_scroll_view.o $(TEST_DIR)/item_tip.o $(TEST_DIR)/item_tip_view.o $(TEST_DIR)/purse.o $(TEST_DIR)/purse_view.o $(TEST_DIR)/panel.o $(TEST_DIR)/stats_view.o $(TEST_DIR)/inventory_view.o $(TEST_DIR)/buttons_view.o $(TEST_DIR)/info_view.o $(TEST_DIR)/vitals_view.o $(TEST_DIR)/log_view.o $(TEST_DIR)/shop_view.o $(TEST_DIR)/character_view.o $(TEST_DIR)/window_store.o $(TEST_DIR)/windows.o $(TEST_DIR)/windows_view.o $(TEST_DIR)/minimap_view.o $(TEST_DIR)/commands.o $(TEST_DIR)/input.o $(TEST_DIR)/buttons.o $(TEST_DIR)/inventory.o $(TEST_DIR)/stats.o $(TEST_DIR)/world_mouse.o $(TEST_DIR)/shop.o $(TEST_DIR)/options.o $(TEST_DIR)/cmdline.o $(TEST_DIR)/roots.o $(TEST_DIR)/settings.o $(TEST_DIR)/connection.o $(TEST_DIR)/server_packets.o -lz $(COMMON_OBJS)

