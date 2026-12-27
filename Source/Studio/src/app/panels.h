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
#include "app/item_wizard.h"
#include "app/workspace.h"
#include "world/art_library.h"
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"

struct PanelState {
    bool every_sprite = false;                       /* the sprite grid shows every sprite, not the map's own */
    std::vector<SpriteUse> floors, fsprites, decors; /* the map's sprites by use */
    std::vector<int> all;            /* the sprites a tile or an item uses: what the map editor offers */
    std::vector<int> item_sprites;   /* the sprites used or kept for new ones: the item editor */
    std::vector<int> spare;          /* the new (imported) sprites nothing uses yet: they fit both tabs */
    std::vector<int> everything;     /* every sprite but the characters': on request */
    int tab_shown = -1;              /* the Terrain Builder's tab as its bar last showed it */
    int scroll_to = -1;              /* a sprite the grid scrolls to (after the eyedropper) */
    const ArtLibrary *art = nullptr; /* added ground tiles and walls lead their tab's grid */
    char object_filter[64] = {};     /* of the ready-made objects */
    Selection *selection = nullptr;  /* where the picker's "select every tile that uses it" puts its answer */
};

enum class Workspace;
struct ViewOptions;

/* the tile at (x, y): numbers, flags, zone, items, the sprites */
void tile_panel(const MapData &map, SpriteStore &store, int x, int y);

/* a small tooltip for tile (x, y): where it is, its floor and object, flags, zone and items */
void tile_tooltip(const MapData &map, int x, int y);

/* pictures for the icons: icons/<name>.png if the folder has it, else the icon is drawn with lines. The tools:
   select, region, pencil, rect, fill, pick, item, wand, area; the workspaces on the rail: terrain, move, flags, zones, areas,
   items, npcs, quests, recipes. Any size, white or light grey on transparent (they are tinted). load() can be called again to
   pick up changed files. */
struct ToolIcons {
    static constexpr int TOOLS = 9;
    std::string folder;                            /* where they were read from */
    SDL_Texture *texture[TOOLS + WORKSPACES] = {}; /* the tools, then the workspaces in rail order */
    SDL_Texture *workspace(int i) const
    {
        return texture[TOOLS + i];
    }
    void load(SDL_Renderer *r, const std::string &dir);
    ~ToolIcons();
};

/* the workspace's tool icons in a row; a click chooses the tool */
void tool_icons(Editor &ed, const ToolIcons &icons, Workspace ws);

/* undo, redo, save and what is unsaved: the same in every workspace. Returns true when Save was pressed. */
bool toolbar(Editor &ed);

/* the sprites as a grid of pictures; a click takes one into the brush for the layer */
void sprite_grid(Editor &ed, SpriteStore &store, const std::vector<int> &list, Layer layer, Selection *selection,
                 int *scroll_to = nullptr);

/* what the Terrain Builder works on: the floors, the fsprites (walls, trees, objects) or the decorations over them */
enum class WorldLayer {
    Floor,
    Fsprite,
    Decor
};
constexpr int WORLD_LAYERS = 3;
/* the brush layer and the part of a tile of each */
inline Layer brush_layer(WorldLayer l)
{
    return l == WorldLayer::Floor ? Layer::Floor : l == WorldLayer::Fsprite ? Layer::Fsprite : Layer::Decor;
}
inline unsigned tile_part(Layer l)
{
    return l == Layer::Floor ? PART_FLOOR : l == Layer::Fsprite ? PART_FSPRITE : PART_DECOR;
}
/* the tabs that choose it; `tab_shown` is the one the bar last showed. True when the choice changed */
bool world_layers(WorldLayer &layer, int &tab_shown);

/* the art library's scenery (walls, trees, tables), which comes with the flags it blocks with: a click makes one the
   brush. The library's entry whose page in Art was asked for, else -1 */
int ready_objects(Editor &ed, SpriteStore &store, PanelState &state);

/* the left panel of each workspace below its tools */
void terrain_panel(Editor &ed, SpriteStore &store, PanelState &state);

/* what the selection tools take and what is selected */
struct SelectUi {
    SelectMask mask;
    Selection sel;
    int zone = 0; /* what "Set zone" gives the selected tiles */
};
/* the layers the selection tools take (tiles, items, NPCs, when `layers`) and the flag filter */
void select_options(SelectUi &ui, bool layers);
void flags_panel(Editor &ed, SelectUi &sel, uint32_t &tint_mask);
void zones_panel(Editor &ed, const MapData &map);
/* the zone being edited: the form is what the fields change, Apply makes it the zone */
struct ZoneUi {
    int form_for = -1;
    Zone form, base;
};
/* the chosen zone's form: name, always-on effects, the weather of each season; Apply, Revert, Delete. Returns what to say. */
std::string zone_form(Editor &ed, MapData &map, ZoneUi &ui, int zone);
void items_panel(Editor &ed, const MapData &map, ItemUi &items, ItemWizard &wizard);
/* the selected tiles' flags (set or clear for all of them), floor, object, zone, and the items and NPCs; returns what to say */
std::string selection_panel(Editor &ed, MapData &map, SelectUi &ui, Workspace ws);

/* the areas: a list to choose from (a click also asks the map to centre on the area), and the chosen one's form: the
   name, how it is told, the four corners; Apply, Revert, Delete. `form` is what is edited. Both return what to say. */
struct AreaUi {
    int selected = -1;
    int form_for = -1;
    Area form, base;
    bool dragging = false;
    bool centre = false; /* the list asks the map to centre on the chosen area */
    char find[64] = {};
};
std::string area_list(Editor &ed, MapData &map, AreaUi &ui, int centre_x, int centre_y);
std::string area_panel(Editor &ed, MapData &map, AreaUi &ui);

/* the width of the rail: the longest name, Dialogue, has a little room on both sides */
constexpr float RAIL = 72;
/* the workspace rail down the window's left side; returns true when another was chosen */
bool workspace_rail(Workspace &current, float height, const ToolIcons &icons);
/* the workspace, tool and brush in words ("Flags - Pencil - set MOVEBLOCK") */
std::string mode_line(Workspace ws, const Editor &ed, const MapData &map, const SelectUi &sel, const ItemUi &items,
                      const NpcUi &npcs);
/* the strip over the map: the mode line and the toggles of what the map draws, at (x, y) */
void map_bar(Workspace ws, ViewOptions &o, bool &zone_tint, bool &area_label, const std::string &mode, float x,
             float y);

#endif
