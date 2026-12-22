/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The windows for placed items: the selected item's fields and the template picker. */
#ifndef STUDIO_ITEM_PANEL_H
#define STUDIO_ITEM_PANEL_H

#include <functional>
#include <set>
#include <string>
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"
#include "world/field_labels.h"
#include "world/template_filter.h"

/* where an item's sprite is chosen from: every sprite but the interface's and the characters' */
struct SpriteChoice {
    SpriteStore *store = nullptr;
    const std::vector<int> *sprites = nullptr;
    SpriteFiles *files = nullptr;                 /* where a new sprite is imported to */
    SDL_Window *window = nullptr;                 /* the file dialog's parent */
    std::function<void(int)> imported;            /* told the number of a sprite just imported */
    const std::vector<int> *everything = nullptr; /* every sprite but the characters': offered on request */
    SDL_Renderer *renderer = nullptr;             /* for the previews of the graphics pack import */
};

/* a button that opens the sprite chooser (existing sprites, or a new one from a PNG or a graphics pack) for each
   number of the array; true when one changed */
bool sprite_field(TomlValue &arr, const SpriteChoice &choice);

/* one field of a record with its widget, added (empty) when the table has not got it; true when the user changed
   it */
bool record_field(const MapData &map, RecordKind kind, const std::string &key, TomlTable &fields,
                  const SpriteChoice *choice);

/* "Pick on the map": what of the selected item the next click on the map sets */
struct MapPick {
    enum class What {
        Nothing,
        Destination, /* where the portal leads */
        MineWall     /* the tile of mine wall number `wall` */
    };
    What what = What::Nothing;
    int wall = 0;

    bool active() const
    {
        return what != What::Nothing;
    }
    bool of_wall(int n) const
    {
        return what == What::MineWall && wall == n;
    }
};

struct ItemUi {
    SpriteChoice choice;
    int selected = -1; /* index into map.items */
    int armed = -1;    /* the template (index into map.item_templates) the next click places */
    MapPick pick;      /* ends when another item is selected */
    bool picker_open = false;
    char filter[64] = {};
    ItemGroup group = ItemGroup::All;
    int driver = -1;                       /* only templates of this item driver, -1 = any */
    ItemFamily family = ItemFamily::Plain; /* the lists show only items and templates of this family */
    TomlTable form;                        /* the fields being edited */
    TomlTable base; /* what the form was made from: when the item changes under it, the form is made again */
    int form_for = -1;
    bool placed = false;         /* the list shows the items placed in the world, else the templates */
    bool go_to = false;          /* the item picked in the list: the camera should go to it */
    int edit_template = -1;      /* the template (index into map.item_templates) whose fields the right panel shows */
    int edit_selected_seen = -1; /* ui.selected when the template form was opened: another pick closes the form */
    TomlTable template_form, template_base;
    int template_form_for = -1;
};

struct ItemPanelResult {
    bool centre = false; /* the camera should go to the item */
    std::string message; /* something to tell the user */
};

struct NpcUi {
    int selected = -1;      /* index into map.npcs */
    int armed = -1;         /* the template (index into map.npcs) the next click copies onto the map */
    bool templates = false; /* the list shows the templates, else the NPCs on the map */
    CharGroup group = CharGroup::All;
    char filter[64] = {};
    TomlTable form, base;
    int form_for = -1;
    /* the bulk form: the values shown, the keys the user changed, and which NPCs it was made for */
    TomlTable bulk_form;
    std::set<std::string> bulk_touched;
    std::vector<int> bulk_for;
};

/* the form of ui.selected follows the item: made again when the item changed under it (undo, a move) */
void follow_item(ItemUi &ui, const PlacedItem &it);
/* the click a pick waited for: sets the selected item's destination or mine wall to (x, y); false: `err` says why not */
bool finish_pick(Editor &ed, const MapData &map, ItemUi &ui, int x, int y, std::string &err);
/* every field of the item form (ui.form against ui.base, the item schema and flag names); true when one changed */
bool item_fields(MapData &map, ItemUi &ui);
/* the selected item's form and its buttons */
ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* a window of its own with the sprite import (one PNG, or sprites from another client's graphics pack); closes with
   its x. Returns the number of a sprite just made, else 0. */
int import_window(const SpriteChoice &choice, bool &open);
/* the form of the template ui.edit_template: Apply, Duplicate as a new template */
ItemPanelResult template_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* the selected NPC's form and its buttons */
ItemPanelResult npc_panel(Editor &ed, MapData &map, SpriteStore &store, NpcUi &ui);
/* several NPCs at once: the fields they share show their value, the ones that differ say so; what the user changes
   (or adds) is set on all of them when applied, the rest stays as each NPC has it. `npcs` are indices into map.npcs. */
ItemPanelResult npc_bulk_panel(Editor &ed, MapData &map, NpcUi &ui, const std::vector<int> &npcs);
/* the list of item templates, filtered; a click arms one (ui.armed) */
void template_list(const MapData &map, ItemUi &ui);
/* the list of the items placed in the world, filtered by name, number, place or text; a click selects one and asks
   the camera to go to it */
void placed_item_list(const MapData &map, ItemUi &ui);
/* the list of NPCs on the map or of the templates, filtered; a click on an NPC returns its index, on a template arms it */
int npc_list(const MapData &map, NpcUi &ui);

#endif
