/* The editor's ImGui windows: the tile inspector, the tools and the sprite picker. */
#ifndef STUDIO_PANELS_H
#define STUDIO_PANELS_H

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

#endif
