# openMerc client build (replaces Borland C++ 5.5)
#
# Windows (default): MinGW-w64 gcc cross-compile, Win32 backend
#   make            build build/openMerc.exe (64-bit Windows, static, no extra DLLs)
#   make package    assemble a runnable client in build/openMerc/
#   make run        package, then run it under Wine (server must be on 127.0.0.1:5555)
#   Needs: sudo apt install gcc-mingw-w64-x86-64
#
# Linux: native gcc, SDL3 backend
#   make PLATFORM=linux          build build/linux/openmerc
#   make PLATFORM=linux package  assemble a runnable client in build/linux/openMerc/
#   make PLATFORM=linux run      package, then run it (server must be on 127.0.0.1:5555)
#   Needs: sudo apt install libsdl3-dev
#
#   make clean      removes build/ (both platforms)
#
# zlib and libpng are built from third_party/ (see third_party/README.md).

PLATFORM ?= win32
RES      = ../../Resources

ifeq ($(PLATFORM),linux)
CC       = gcc
AR       = ar
BUILD    = build/linux
EXE      = $(BUILD)/openmerc
PKG      = $(BUILD)/openMerc
PLAT_SRCS   = platform_sdl.c sound_sdl.c net_posix.c sys_posix.c
PLAT_OBJS   =
PLAT_CFLAGS := $(shell pkg-config --cflags sdl3)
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
PLAT_SRCS   = platform_win32.c sound_win32.c
PLAT_OBJS   = $(BUILD)/merc.res.o
PLAT_CFLAGS =
ZLIB_DEFS   =
LDFLAGS  = -mwindows -static -static-libgcc -Wl,--stack,1048576
LIBS     = -ldsound -lwsock32 -lcomdlg32 -lgdi32 -luser32 -lwinmm -ldxguid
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

.PHONY: all package run clean

all: $(EXE)

$(EXE): $(OBJS) $(LIBPNG) $(LIBZ)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBPNG) $(LIBZ) $(LIBS)

$(BUILD)/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD)/merc.res.o: merc.rc merc.rh mouse.cur tlb.ico $(wildcard res/*.cur)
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

# runnable client folder, like the old make.bat produced
ifeq ($(PLATFORM),linux)
# sound files are lower-cased (11.WAV -> 11.wav): the game asks for lower
# case and Linux file names are case-sensitive. The cursors are the
# original .cur files, read by platform_sdl.c.
package: $(EXE)
	mkdir -p $(PKG)/gfx $(PKG)/sfx $(PKG)/cursors
	cp -f $(EXE) $(PKG)/
	cp "$(RES)/Packaged Graphics/"*.dat "$(RES)/Packaged Graphics/"*.idx $(PKG)/
	for f in $(RES)/Sound/sfx/*; do \
		cp "$$f" "$(PKG)/sfx/$$(basename "$$f" | tr 'A-Z' 'a-z')"; \
	done
	cp mouse.cur res/cursor*.cur $(PKG)/cursors/

run: package
	cd $(PKG) && ./openmerc
else
package: $(EXE)
	mkdir -p $(PKG)/gfx $(PKG)/sfx
	cp $(EXE) $(PKG)/
	cp "$(RES)/Packaged Graphics/"*.dat "$(RES)/Packaged Graphics/"*.idx $(PKG)/
	cp $(RES)/Sound/sfx/* $(PKG)/sfx/
	rm -f $(PKG)/ddraw.dll $(PKG)/wined3d.dll $(PKG)/libwine.dll
	# no bundled DLLs: Resources/DLLs are 32-bit and would stop a 64-bit
	# client from starting on Windows (the program folder is searched first)

run: package
	./run_wine.sh $(PKG)
endif

clean:
	rm -rf $(BUILD)
