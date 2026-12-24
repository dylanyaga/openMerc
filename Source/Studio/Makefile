# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# openMerc Studio: the game's editor (Linux and Windows, SDL3 + Dear ImGui)
#   Needs: sudo apt install libsdl3-dev
#   make        builds build/linux/openmerc-studio
#   make run    builds and starts it
#   make test   unit tests (doctest) and check-format
#   make test-deep   the tests and every workspace under ASan + UBSan, then the
#                    fuzzers (needs clang; before a push or a milestone)
# Windows: MinGW-w64 g++ cross-compile (64-bit)
#   make PLATFORM=windows        builds build/windows/openmerc-studio.exe and
#                                SDL3.dll beside it; the first run downloads
#                                the official SDL3 MinGW developer release
#                                into deps/ (pinned version, SHA-256 checked)
#   make PLATFORM=windows deps   only that download
#   make PLATFORM=windows run    build, then run it under Wine
#   Needs: sudo apt install g++-mingw-w64-x86-64 curl

PLATFORM ?= linux
IMGUI    := ../third_party/imgui

# SDL3 for the Windows build: official release asset (same pin as the client)
SDL_VER    = 3.4.2
SDL_SHA256 = 7b8f0c5453ea68e7afc6bacb79c44b8492aa312fce712fb3be5a7b3ada393cb2
SDL_TGZ    = deps/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_URL    = https://github.com/libsdl-org/SDL/releases/download/release-$(SDL_VER)/SDL3-devel-$(SDL_VER)-mingw.tar.gz
SDL_ROOT   = deps/SDL3-$(SDL_VER)
SDL_DIR    = $(SDL_ROOT)/x86_64-w64-mingw32
SDL_STAMP  = $(SDL_ROOT)/.extracted

# every core unless -j is given
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(shell nproc 2>/dev/null || echo 4)
endif

ifeq ($(PLATFORM),linux)
CXX      ?= g++
BUILD    := build/obj
PROGRAM  := build/linux/openmerc-studio
SDL_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL_LIBS   := $(shell pkg-config --libs sdl3)
PLAT_LIBS  := -pthread
PLAT_DEPS  :=
else ifeq ($(PLATFORM),windows)
TARGET   ?= x86_64-w64-mingw32
CXX      := $(TARGET)-g++
BUILD    := build/obj-windows
PROGRAM  := build/windows/openmerc-studio.exe
SDL_CFLAGS := -I$(SDL_DIR)/include -DNOMINMAX
SDL_LIBS   := -L$(SDL_DIR)/lib -lSDL3
# SDL3 is a DLL; libgcc, libstdc++ and winpthreads are linked statically
PLAT_LIBS  := -mwindows -static-libstdc++ -static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic
PLAT_DEPS  := $(SDL_STAMP)
else
$(error PLATFORM must be linux (the default) or windows)
endif
TESTBIN  := $(BUILD)/run-tests

OPT      = -O2
# WERROR: make test and test-deep set it to -Werror; a plain make only shows a warning
WERROR   =
CXXFLAGS = -std=gnu++20 -Wall -Wshadow -Wformat=2 $(WERROR) $(OPT) -g -fwrapv -fno-strict-aliasing -Isrc -I.. -I$(BUILD)/gen -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS)

# everything but main(): the tests link it too
STUDIO_SRCS = $(sort $(filter-out src/app/main.cpp,$(wildcard src/*/*.cpp)))
COMMON_SRCS = ../Common/art_text.cpp ../Common/sprite_numbers.cpp ../Common/file_dialog.cpp ../Common/toml.cpp ../Common/quote.cpp ../Common/content_text.cpp ../Common/content_read.cpp ../Common/placed.cpp ../Common/placed_item.cpp ../Common/placed_npc.cpp ../Common/zone_text.cpp ../Common/recipe_text.cpp ../Common/labels.cpp ../Common/area_text.cpp ../Common/quest_text.cpp ../Common/knowledge_text.cpp ../Common/knowledge_talk.cpp ../Common/game_tables.cpp
IMGUI_SRCS = $(IMGUI)/imgui.cpp $(IMGUI)/imgui_draw.cpp $(IMGUI)/imgui_tables.cpp $(IMGUI)/imgui_widgets.cpp \
	$(IMGUI)/imgui_impl_sdl3.cpp $(IMGUI)/imgui_impl_sdlrenderer3.cpp

obj = $(addprefix $(BUILD)/,$(patsubst ../%,%,$(1:%.cpp=%.o)))
STUDIO_OBJS = $(call obj,$(STUDIO_SRCS) $(COMMON_SRCS))
MAIN_OBJ    = $(call obj,src/app/main.cpp)
IMGUI_OBJS  = $(patsubst $(IMGUI)/%.cpp,$(BUILD)/imgui/%.o,$(IMGUI_SRCS))

all: $(PROGRAM)

$(PROGRAM): $(MAIN_OBJ) $(STUDIO_OBJS) $(IMGUI_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) $(PLAT_LIBS) $(EXTRA_LDFLAGS)
	cp -u res/openmerc-studio-256.png $(dir $@)openmerc-studio.png
ifeq ($(PLATFORM),windows)
	cp -u $(SDL_DIR)/bin/SDL3.dll $(dir $@)
endif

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

$(BUILD)/imgui/%.o: $(IMGUI)/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++20 -O2 -g -w -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS) -c -o $@ $<

# the item drivers' names and data slot meanings, from their list (the server's admin app gets them the same way)
$(BUILD)/gen/driver_info.inc: ../Common/itemdrivers.h ../Common/driver_info.py
	@mkdir -p $(dir $@)
	python3 -I ../Common/driver_info.py $< $@
$(BUILD)/Common/labels.o: $(BUILD)/gen/driver_info.inc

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

# ---- the desktop's launcher and icon (Linux; the dock takes the icon from here) ----
APPDIR   ?= $(HOME)/.local/share/applications

# the launcher names the picture by its path: a new name in the icon theme is not seen by a running GNOME
install-desktop: $(PROGRAM)
	mkdir -p $(APPDIR)
	sed 's|@PROGRAM@|$(CURDIR)/$(PROGRAM)|g;s|@ICON@|$(CURDIR)/res/openmerc-studio-256.png|g' res/openmerc-studio.desktop.in > $(APPDIR)/openmerc-studio.desktop
	-update-desktop-database $(APPDIR) 2>/dev/null

# ---- tests ----
TEST_SRCS = $(sort $(wildcard tests/*.cpp))
TEST_OBJS = $(call obj,$(TEST_SRCS) ../Common/tests/ui_screen.cpp)

# (the tests' own code at -O1: it compiles faster than at -O2, and at -O0 the tests ran 3 seconds longer)
$(BUILD)/tests/%.o: tests/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) $(filter-out $(OPT),$(CXXFLAGS)) -O1 -I../third_party/doctest -DSTUDIO_SOURCE_DIR='"$(CURDIR)"' -MMD -MP -c -o $@ $<

# ImGui with its test hooks, by which the tests find a widget by the words on it (Common/tests/ui_screen.h)
TEST_IMGUI_OBJS = $(IMGUI_OBJS:$(BUILD)/imgui/%=$(BUILD)/imgui-hooks/%)

$(BUILD)/imgui-hooks/%.o: $(IMGUI)/%.cpp | $(PLAT_DEPS)
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++20 -O2 -g -w -DIMGUI_ENABLE_TEST_ENGINE -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS) -c -o $@ $<
$(BUILD)/Common/tests/ui_screen.o: CXXFLAGS += -DIMGUI_ENABLE_TEST_ENGINE -I../third_party/doctest

# (Studio's objects first: of an inline function both have, the linker keeps the first one, the optimized)
$(TESTBIN): $(STUDIO_OBJS) $(TEST_IMGUI_OBJS) $(TEST_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) $(PLAT_LIBS) $(EXTRA_LDFLAGS)

# what the tests reach: $(COV)/report.txt, $(COV)/unrun.txt
COV = $(BUILD)/coverage
.PHONY: coverage
coverage:
	$(MAKE) BUILD=$(COV)/obj EXTRA_CXXFLAGS="--coverage -O0" EXTRA_LDFLAGS=--coverage $(COV)/obj/run-tests
	find $(COV)/obj -name '*.gcda' -delete
	$(COV)/obj/run-tests > $(COV)/tests.log 2>&1 || { tail -20 $(COV)/tests.log; exit 1; }
	python3 -I ../tools/coverage.py $(COV)/report.txt $(COV)/unrun.txt tests=$(COV)/obj -- $(STUDIO_SRCS)

test: WERROR = -Werror
test: $(TESTBIN) check-format
	$(TESTBIN)

# ---- the deep tests (Linux): sanitizer builds in folders of their own, never in build/linux ----
SAN_FLAGS  = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
SAN_ENV    = UBSAN_OPTIONS=print_stacktrace=1
SAN_DIR    = build/san
FUZZ_DIR   = build/fuzz
DEEP_FUZZ ?= 120

test-deep:
	$(MAKE) WERROR=-Werror PLATFORM=linux BUILD=$(SAN_DIR)/obj PROGRAM=$(SAN_DIR)/openmerc-studio \
		EXTRA_CXXFLAGS="$(SAN_FLAGS)" EXTRA_LDFLAGS="$(SAN_FLAGS)" $(SAN_DIR)/openmerc-studio $(SAN_DIR)/obj/run-tests
	$(SAN_ENV) $(SAN_DIR)/obj/run-tests
	$(SAN_ENV) ASAN_OPTIONS=detect_leaks=0 tests/screens.sh $(SAN_DIR)/openmerc-studio $(SAN_DIR)/screens
	$(MAKE) WERROR=-Werror PLATFORM=linux CXX=clang++ BUILD=$(FUZZ_DIR)/obj EXTRA_CXXFLAGS="-fsanitize=fuzzer-no-link $(SAN_FLAGS)" \
		$(FUZZ_DIR)/fuzz_pack $(FUZZ_DIR)/fuzz_content
	python3 -I tests/fuzz/make_seeds.py $(FUZZ_DIR)/seeds/pack ../Server/content
	$(SAN_ENV) tests/fuzz/check_fuzz.sh $(DEEP_FUZZ) $(FUZZ_DIR) $(FUZZ_DIR)
	@echo "test-deep: all passed"

$(FUZZ_DIR)/fuzz_%: tests/fuzz/fuzz_%.cpp $(STUDIO_OBJS) $(IMGUI_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -fsanitize=fuzzer -o $@ $^ $(SDL_LIBS) $(PLAT_LIBS)

FORMAT_FILES = $(shell find src tests -name '*.cpp' -o -name '*.h' | sort)
format:
	@../tools/clang-format -i $(FORMAT_FILES)
check-format:
	@../tools/clang-format --dry-run -Werror $(FORMAT_FILES) && echo "check-format: OK"

clean:
	rm -rf build

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

.PHONY: all deps run install-desktop test test-deep format check-format clean
