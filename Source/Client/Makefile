# openMerc client build: MinGW-w64 gcc cross-compile (replaces Borland C++ 5.5)
#
#   make            build build/openMerc.exe (64-bit Windows, static, no extra DLLs)
#   make package    assemble a runnable client in build/openMerc/
#   make run        package, then run it under Wine (server must be on 127.0.0.1:5555)
#   make clean
#
# Needs: sudo apt install gcc-mingw-w64-x86-64
# zlib and libpng are built from third_party/ (see third_party/README.md).

TARGET  ?= x86_64-w64-mingw32
CC       = $(TARGET)-gcc
AR       = $(TARGET)-ar
WINDRES  = $(TARGET)-windres

BUILD    = build
EXE      = $(BUILD)/openMerc.exe
PKG      = $(BUILD)/openMerc
RES      = ../../Resources

# -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing keep the
# semantics the legacy code was written against (same set as the server).
LEGACY   = -std=gnu99 -fcommon -fgnu89-inline -fwrapv -fno-strict-aliasing
CFLAGS   = -O2 -g $(LEGACY) -Wall -Wno-unknown-pragmas -Wno-pointer-sign \
           -Ithird_party/zlib -Ithird_party/libpng $(EXTRA_CFLAGS)
LDFLAGS  = -mwindows -static -static-libgcc -Wl,--stack,1048576
LIBS     = -ldsound -lwsock32 -lcomdlg32 -lgdi32 -luser32 -lwinmm -ldxguid

SRCS     = main.c options.c dd.c engine.c inter.c socket.c conv.c \
           platform_win32.c sound_win32.c setup_screen.c
OBJS     = $(SRCS:%.c=$(BUILD)/%.o) $(BUILD)/merc.res.o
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
	$(CC) -O2 -g -w -Ithird_party/zlib -c -o $@ $<

$(BUILD)/libpng/%.o: third_party/libpng/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w -Ithird_party/zlib -Ithird_party/libpng -DPNG_ARM_NEON_OPT=0 -c -o $@ $<

$(LIBZ): $(ZLIB_OBJS)
	$(AR) rcs $@ $^

$(LIBPNG): $(PNG_OBJS)
	$(AR) rcs $@ $^

# runnable client folder, like the old make.bat produced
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

clean:
	rm -rf $(BUILD)
