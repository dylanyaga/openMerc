# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

# openMerc Studio: the game's editor (Linux, SDL3 + Dear ImGui)
#   Needs: sudo apt install libsdl3-dev
#   make        builds build/linux/openmerc-studio
#   make run    builds and starts it
#   make test   unit tests (doctest) and check-format

CXX      ?= g++
BUILD    := build/obj
PROGRAM  := build/linux/openmerc-studio
TESTBIN  := $(BUILD)/run-tests
IMGUI    := ../third_party/imgui

SDL_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL_LIBS   := $(shell pkg-config --libs sdl3)

CXXFLAGS = -std=gnu++20 -Wall -Wshadow -O2 -g -fwrapv -fno-strict-aliasing -Isrc -I.. -I$(BUILD)/gen -I$(IMGUI) $(SDL_CFLAGS) $(EXTRA_CXXFLAGS)

# what the editor and the tests share (no window)
CORE_SRCS = src/world/map_data.cpp src/world/map_flags.cpp src/world/named_flags.cpp src/world/light.cpp src/world/sprite_kinds.cpp src/world/place_search.cpp src/world/map_check.cpp src/world/area_names.cpp src/gfx/sprite_files.cpp src/view/overview.cpp src/world/chunk_writer.cpp src/world/record_file.cpp src/world/field_labels.cpp src/world/template_filter.cpp src/edit/editor.cpp src/edit/editor_region.cpp src/edit/editor_select.cpp src/app/workspace.cpp
# the editor itself
APP_SRCS  = src/app/main.cpp src/app/panels.cpp src/app/workspace_panels.cpp src/app/recipe_panel.cpp src/app/context_menu.cpp src/app/goto_panel.cpp src/app/sprite_cell.cpp src/app/item_panel.cpp src/gfx/sprite_store.cpp src/view/map_view.cpp
COMMON_SRCS = ../Common/toml.cpp ../Common/quote.cpp ../Common/content_text.cpp ../Common/content_read.cpp ../Common/zone_text.cpp ../Common/recipe_text.cpp ../Common/labels.cpp ../Common/area_text.cpp
IMGUI_SRCS = $(IMGUI)/imgui.cpp $(IMGUI)/imgui_draw.cpp $(IMGUI)/imgui_tables.cpp $(IMGUI)/imgui_widgets.cpp \
	$(IMGUI)/imgui_impl_sdl3.cpp $(IMGUI)/imgui_impl_sdlrenderer3.cpp

obj = $(addprefix $(BUILD)/,$(patsubst ../%,%,$(1:%.cpp=%.o)))
CORE_OBJS   = $(call obj,$(CORE_SRCS) $(COMMON_SRCS))
APP_OBJS    = $(call obj,$(APP_SRCS))
IMGUI_OBJS  = $(patsubst $(IMGUI)/%.cpp,$(BUILD)/imgui/%.o,$(IMGUI_SRCS))

all: $(PROGRAM)

$(PROGRAM): $(APP_OBJS) $(CORE_OBJS) $(IMGUI_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) -pthread

$(BUILD)/imgui/%.o: $(IMGUI)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++20 -O2 -g -w -I$(IMGUI) $(SDL_CFLAGS) -c -o $@ $<

# the item drivers' names and data slot meanings, from the server's itemdrivers.h (as the server's admin app gets them)
$(BUILD)/gen/driver_info.inc: ../Server/src/core/itemdrivers.h ../Common/driver_info.py
	@mkdir -p $(dir $@)
	python3 -I ../Common/driver_info.py $< $@
$(BUILD)/Common/labels.o: $(BUILD)/gen/driver_info.inc

$(BUILD)/Common/%.o: ../Common/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<

run: $(PROGRAM)
	$(PROGRAM)

# ---- tests ----
TEST_SRCS = tests/test_studio.cpp
TEST_OBJS = $(call obj,$(TEST_SRCS))

$(BUILD)/tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I../third_party/doctest -DSTUDIO_SOURCE_DIR='"$(CURDIR)"' -MMD -MP -c -o $@ $<

$(TESTBIN): $(TEST_OBJS) $(CORE_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) -o $@ $^ $(SDL_LIBS) -pthread

test: $(TESTBIN) check-format
	$(TESTBIN)

FORMAT_FILES = $(shell find src tests -name '*.cpp' -o -name '*.h' | sort)
format:
	../tools/clang-format -i $(FORMAT_FILES)
check-format:
	@../tools/clang-format --dry-run -Werror $(FORMAT_FILES) && echo "check-format: OK"

clean:
	rm -rf build

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)

.PHONY: all run test format check-format clean
