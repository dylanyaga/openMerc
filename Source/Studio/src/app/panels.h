/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The editor's ImGui windows: the tile inspector, the tools and the sprite picker. */
#ifndef STUDIO_PANELS_H
#define STUDIO_PANELS_H

#include <cstdint>
#include <vector>
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"

struct PanelState {
    bool picker_open = false;
    bool picker_jump = false; /* show the tab picker_tab (set by Browse) */
    int picker_tab = 0;       /* 0 floors on the map, 1 objects on the map, 2 all */
    int picker_columns = 0;
    std::vector<SpriteUse> floors, objects; /* the map's sprites by use */
    std::vector<int> all;                   /* every sprite with a file */
};

/* the tile at (x, y): numbers, flags, zone, items, the sprites */
void tile_panel(const MapData &map, SpriteStore &store, int x, int y);

/* the tool window: tool, layer, brush values, undo/redo, save. Returns true when Save was pressed. */
bool tool_panel(Editor &ed, const MapData &map, SpriteStore &store, PanelState &state);

/* the sprite picker window (when state.picker_open); a click sets the brush's sprite */
void sprite_picker(Editor &ed, SpriteStore &store, PanelState &state);

struct ViewOptions;

/* the Show window (when open): what the map draws (floors, objects, items, NPCs, walls hidden or see-through, the
   light radius, grid, area names); flags_open is the Show flags window's switch */
void show_window(bool &open, ViewOptions &o, bool &flags_open);

/* the flags window (when open): a checkbox with a colour swatch per map flag; mask holds the bits shown on the map */
void flags_window(bool &open, uint32_t &mask);

#endif
