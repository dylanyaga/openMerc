# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# openMerc Sprite Studio: makes the pictures of the game's characters (Linux and Windows)
#   Needs: sudo apt install libsdl3-dev
#   make        builds build/linux/openmerc-sprite-studio
#   make run    builds and starts it
#   make test   unit tests (doctest) and check-format
#   make coverage    what the tests reach (build/obj/coverage/report.txt)
#   make test-deep   the tests under ASan + UBSan (before a push or a milestone)
#   make dist        a package others can download, in dist/: the program, the characters, and the game's own to compare
#                    with. Built in a container with an older Linux (../tools/old-linux), so that it runs on other
#                    systems than this one. Needs docker
# Windows: MinGW-w64 g++ cross-compile (64-bit)
#   make PLATFORM=windows        builds build/windows/openmerc-sprite-studio.exe and
#                                SDL3.dll beside it; the first run downloads
#                                the official SDL3 MinGW developer release
#                                into deps/ (pinned version, SHA-256 checked)
#   make PLATFORM=windows deps   only that download
#   make PLATFORM=windows run    build, then run it under Wine
#   make PLATFORM=windows dist   the package for Windows, a zip file
#   Needs: sudo apt install g++-mingw-w64-x86-64 curl

# of the packages (make dist): three numbers
VERSION  := 0.1.0

PLATFORM ?= linux
IMGUI    := ../third_party/imgui

# SDL3 for the Windows build (make deps)
include ../tools/sdl.mk

# every core unless -j is given
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(shell nproc 2>/dev/null || echo 4)
endif

ifeq ($(PLATFORM),linux)
CXX      ?= g++
BUILD    := build/obj
PROGRAM  := build/linux/openmerc-sprite-studio
SDL_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL_LIBS   := $(shell pkg-config --libs sdl3)
PLAT_LIBS  := -pthread
PLAT_DEPS  :=
PLAT_OBJS  :=
ifdef IN_OLD_LINUX
# in the container of "make dist": it takes along what other systems may not have, and finds SDL3 in its own folder
BUILD      := build/obj-old-linux
PROGRAM    := build/old-linux/openmerc-sprite-studio
SDL_LIBS   := -L/usr/local/lib -lSDL3
PLAT_LIBS  += -static-libstdc++ -static-libgcc -Wl,-rpath,'$$ORIGIN'
endif
else ifeq ($(PLATFORM),windows)
TARGET   ?= x86_64-w64-mingw32
CXX      := $(TARGET)-g++
BUILD    := build/obj-windows
PROGRAM  := build/windows/openmerc-sprite-studio.exe
SDL_CFLAGS := -I$(SDL_DIR)/include -DNOMINMAX
SDL_LIBS   := -L$(SDL_DIR)/lib -lSDL3
# SDL3 is a DLL; libgcc, libstdc++ and winpthreads are linked statically. No console window opens beside the program
PLAT_LIBS  := -mwindows -static-libstdc++ -static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
PLAT_DEPS  := $(SDL_STAMP)
PLAT_OBJS   = $(BUILD)/windows.res.o
else
$(error PLATFORM must be linux (the default) or windows)
endif
TESTBIN  := $(BUILD)/run-tests

OPT      = -O2
# WERROR: make test and test-deep set it to -Werror; a plain make only shows a warning
WERROR   =
CXXFLAGS = -std=gnu++20 -Wall -Wshadow -Wformat=2 $(WERROR) $(OPT) -g -fwrapv -fno-strict-aliasing -Isrc -I.. -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS)

# everything but main(): the tests link it too
FIGURES_SRCS = $(sort $(filter-out src/app/main.cpp,$(wildcard src/*/*.cpp)))
COMMON_SRCS  = ../Common/toml.cpp ../Common/quote.cpp ../Common/sprite_book.cpp ../Common/sprite_numbers.cpp ../Common/sprite_change.cpp \
	../Common/file_dialog.cpp ../Common/find_folder.cpp ../Common/ask_folder.cpp ../Common/ui_frame.cpp ../Common/ui_window.cpp
IMGUI_SRCS   = $(IMGUI)/imgui.cpp $(IMGUI)/imgui_draw.cpp $(IMGUI)/imgui_tables.cpp $(IMGUI)/imgui_widgets.cpp \
	$(IMGUI)/imgui_impl_sdl3.cpp $(IMGUI)/imgui_impl_sdlrenderer3.cpp

obj = $(addprefix $(BUILD)/,$(patsubst ../%,%,$(1:%.cpp=%.o)))
FIGURES_OBJS = $(call obj,$(FIGURES_SRCS) $(COMMON_SRCS))
MAIN_OBJ     = $(call obj,src/app/main.cpp)
IMGUI_OBJS   = $(patsubst $(IMGUI)/%.cpp,$(BUILD)/imgui/%.o,$(IMGUI_SRCS))

all: $(PROGRAM)

$(PROGRAM): $(MAIN_OBJ) $(FIGURES_OBJS) $(IMGUI_OBJS) $(PLAT_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) $(PLAT_LIBS) $(EXTRA_LDFLAGS)
ifeq ($(PLATFORM),windows)
	cp -u $(SDL_DIR)/bin/SDL3.dll $(dir $@)
endif

comma := ,
$(BUILD)/windows.res.o: res/windows.rc res/windows.manifest ../Client/res/tlb.ico Makefile
	@mkdir -p $(dir $@)
	$(TARGET)-windres -DVERSION_TEXT='\"$(VERSION)\"' -DVERSION_NUMBERS=$(subst .,$(comma),$(VERSION)),0 -O coff -o $@ $<

$(BUILD)/imgui/%.o: $(IMGUI)/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++20 -O2 -g -w -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS) -c -o $@ $<

$(BUILD)/Common/%.o: ../Common/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(BUILD)/%.o: %.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

ifeq ($(PLATFORM),windows)
run: $(PROGRAM)
	wine $(PROGRAM)
else
run: $(PROGRAM)
	$(PROGRAM)
endif

# ---- a package others can download ----
DIST_NAME  = openMerc-Sprite-Studio-$(VERSION)-$(PLATFORM)
PARTS      = build/parts-$(PLATFORM)
DIST_FILES = $(PARTS)/README.txt=README.txt ../Server/LICENSE.MD=LICENSE.txt $(IMGUI)/LICENSE.txt=Licences/DearImGui.txt \
	../../Resources/Figures=Resources/Figures ../../Resources/Sprites/characters=Resources/Sprites/characters

ifeq ($(PLATFORM),windows)
dist: $(PROGRAM)
	@mkdir -p $(PARTS)
	$(TARGET)-strip -o $(PARTS)/openmerc-sprite-studio.exe $(PROGRAM)
	sed -e '/@START@/{r res/start-windows.txt' -e 'd}' res/README.txt.in | sed 's/@VERSION@/$(VERSION)/' >$(PARTS)/README.txt
	python3 -I ../tools/package.py dist/$(DIST_NAME).zip '!$(PARTS)/openmerc-sprite-studio.exe=openmerc-sprite-studio.exe' \
		$(SDL_DIR)/bin/SDL3.dll=SDL3.dll $(SDL_ROOT)/LICENSE.txt=Licences/SDL3.txt \
		res/winpthreads-LICENSE.txt=Licences/winpthreads.txt $(DIST_FILES)
else
OLD_LINUX = openmerc-old-linux
dist:
	@mkdir -p $(PARTS)
	docker build -t $(OLD_LINUX) --build-arg SDL_VER=$(SDL_VER) --build-arg SDL_SHA256=$(SDL_SOURCE_SHA256) ../tools/old-linux
	docker run --rm --network none --user $$(id -u):$$(id -g) -v $(abspath ..):/Source -w /Source/SpriteStudio $(OLD_LINUX) \
		make IN_OLD_LINUX=1 CXX=g++-12
	docker run --rm --network none $(OLD_LINUX) cat /usr/local/lib/libSDL3.so.0 >$(PARTS)/libSDL3.so.0
	docker run --rm --network none $(OLD_LINUX) cat /usr/local/share/SDL3-LICENSE.txt >$(PARTS)/SDL3-LICENSE.txt
	strip -o $(PARTS)/openmerc-sprite-studio build/old-linux/openmerc-sprite-studio
	@# the readme names the newest glibc the two ask for
	glibc=$$(cat $(PARTS)/openmerc-sprite-studio $(PARTS)/libSDL3.so.0 | grep -aoE 'GLIBC_2\.[0-9]+' | sort -uV | tail -n 1) && \
		sed -e '/@START@/{r res/start-linux.txt' -e 'd}' res/README.txt.in | \
		sed -e 's/@VERSION@/$(VERSION)/' -e "s/@GLIBC@/$${glibc#GLIBC_}/" >$(PARTS)/README.txt
	python3 -I ../tools/package.py dist/$(DIST_NAME).tar.gz '!$(PARTS)/openmerc-sprite-studio=openmerc-sprite-studio' \
		$(PARTS)/libSDL3.so.0=libSDL3.so.0 $(PARTS)/SDL3-LICENSE.txt=Licences/SDL3.txt $(DIST_FILES)
endif

# ---- tests ----
TEST_OBJS = $(call obj,$(sort $(wildcard tests/*.cpp)) ../Common/tests/ui_screen.cpp)

# ImGui with its test hooks, by which the tests find a widget by the words on it (Common/tests/ui_screen.h)
TEST_IMGUI_OBJS = $(IMGUI_OBJS:$(BUILD)/imgui/%=$(BUILD)/imgui-hooks/%)

$(BUILD)/imgui-hooks/%.o: $(IMGUI)/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++20 -O2 -g -w -DIMGUI_ENABLE_TEST_ENGINE -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS) -c -o $@ $<
$(BUILD)/Common/tests/ui_screen.o: CXXFLAGS += -DIMGUI_ENABLE_TEST_ENGINE -I../third_party/doctest

$(BUILD)/tests/%.o: tests/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) $(filter-out $(OPT),$(CXXFLAGS)) -O1 -I../third_party/doctest -MMD -MP -c -o $@ $<

$(TESTBIN): $(FIGURES_OBJS) $(TEST_IMGUI_OBJS) $(TEST_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) $(PLAT_LIBS) $(EXTRA_LDFLAGS)

# what the tests reach: $(COV)/report.txt, $(COV)/unrun.txt. On one core: several would wait for each other's counts.
COV = $(BUILD)/coverage
coverage:
	$(MAKE) BUILD=$(COV)/obj EXTRA_CXXFLAGS="--coverage -O1" EXTRA_LDFLAGS=--coverage $(COV)/obj/run-tests
	find $(COV)/obj -name '*.gcda' -delete
	taskset -c 0 $(COV)/obj/run-tests > $(COV)/tests.log 2>&1 || { tail -20 $(COV)/tests.log; exit 1; }
	python3 -I ../tools/coverage.py $(COV)/report.txt $(COV)/unrun.txt tests=$(COV)/obj -- $(FIGURES_SRCS)

test: WERROR = -Werror
test: $(TESTBIN) check-format check-bans
	$(TESTBIN)

# the sanitizer build, in a folder of its own
SAN_FLAGS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
SAN_DIR   = build/san

test-deep:
	$(MAKE) WERROR=-Werror PLATFORM=linux BUILD=$(SAN_DIR) EXTRA_CXXFLAGS="$(SAN_FLAGS)" EXTRA_LDFLAGS="$(SAN_FLAGS)" $(SAN_DIR)/run-tests
	UBSAN_OPTIONS=print_stacktrace=1 $(SAN_DIR)/run-tests
	@echo "test-deep: all passed"

FORMAT_FILES = $(shell find src tests -name '*.cpp' -o -name '*.h' | sort)
format:
	@../tools/clang-format -i $(FORMAT_FILES)
check-format:
	@../tools/clang-format --dry-run -Werror $(FORMAT_FILES) && echo "check-format: OK"
# what the code may not contain (../tools/bans.toml)
check-bans:
	@python3 -I ../tools/bans.py ../tools/bans.toml

clean:
	rm -rf build

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

.PHONY: all deps run dist test test-deep coverage format check-format check-bans clean
