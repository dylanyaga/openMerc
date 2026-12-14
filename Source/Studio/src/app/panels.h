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

#include <SDL3/SDL.h>
#include <cstdint>
#include <string>
#include <vector>
#include "app/item_panel.h"
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"

struct PanelState {
    int palette_tab = 0;                    /* All, Floors, Walls, Items, NPCs, Flags */
    int palette_jump = 0;                   /* 1 + the tab to show next frame (set by Browse), 0 = none */
    std::vector<SpriteUse> floors, objects; /* the map's sprites by use */
    std::vector<int> all;                   /* the sprites a tile or an item uses: what the map editor offers */
    std::vector<int> item_sprites;          /* every sprite but the interface and the characters: the item editor */
};

/* the tile at (x, y): numbers, flags, zone, items, the sprites */
void tile_panel(const MapData &map, SpriteStore &store, int x, int y);

/* the tool window: tool, layer, brush values, undo/redo, save. Returns true when Save was pressed. */
bool tool_panel(Editor &ed, const MapData &map, SpriteStore &store, PanelState &state);

/* pictures for the tool icons: icons/<name>.png (select, region, pencil, rect, fill, pick, item, wand) if the folder has
   them, else the icon is drawn with lines */
struct ToolIcons {
    SDL_Texture *texture[8] = {};
    void load(SDL_Renderer *r, const std::string &dir);
};

/* the tool icons in a row; a click chooses the tool */
void tool_icons(Editor &ed, const ToolIcons &icons);

/* the palette: tabs All, Floors, Walls, Items, NPCs, Flags. Sprites and flags go into the brush, an item template is
   armed in `items`; returns the index of the NPC clicked in the list, or -1. show_mask: the map flags shown. */
int palette(Editor &ed, MapData &map, SpriteStore &store, PanelState &state, ItemUi &items, NpcUi &npcs,
            uint32_t &show_mask);

/* what the selection tools take and what is selected */
struct SelectUi {
    SelectMask mask;
    Selection sel;
};
/* the layers the selection tools take (tiles, items, NPCs) and the flag filter; shown with a selection tool */
void select_options(SelectUi &ui);
/* the selected tiles' flags (set or clear for all of them), floor, object, zone, and the items and NPCs; returns what to say */
std::string selection_panel(Editor &ed, MapData &map, SelectUi &ui);

/* the chosen area's form: the name, how it is told, the four corners; Apply, Revert, Delete, and a list to choose
   from. \`form\` is what is edited. Returns what to say. */
struct AreaUi {
    int selected = -1;
    int form_for = -1;
    Area form, base;
    bool dragging = false;
};
std::string area_panel(Editor &ed, MapData &map, AreaUi &ui, int centre_x, int centre_y);

struct ViewOptions;

/* what the map draws: floors, objects, items, NPCs, walls hidden or see-through, light, grid, area names, zones */
void show_panel(ViewOptions &o, PanelState &state);

#endif
