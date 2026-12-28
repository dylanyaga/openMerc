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

#include <set>
#include <string>
#include "app/sprite_chooser.h"
#include "edit/editor.h"
#include "gfx/sprite_store.h"
#include "world/map_data.h"
#include "world/field_labels.h"
#include "world/template_filter.h"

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
    int selected = -1;   /* index into map.items */
    int armed = -1;      /* the kind (index into map.item_templates) the next click places */
    TomlTable armed_own; /* a record whose name, texts and slots it is placed with; empty: as the kind has them */
    MapPick pick;        /* ends when another item is selected */
    bool picker_open = false;
    char filter[64] = {};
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

    /* the next click places this kind (-1: nothing) */
    void arm(int kind, const TomlTable &own = {})
    {
        armed = kind;
        armed_own = own;
    }
};

struct ItemPanelResult {
    bool centre = false; /* the camera should go to the item */
    std::string message; /* something to tell the user */
};

struct NpcUi {
    int selected = -1;      /* index into map.npcs */
    int armed = -1;         /* the kind (index into map.npcs) the next click places on the map */
    TomlTable armed_own;    /* a record whose own values it is placed with; empty: as the kind has them */
    int came_from = -1;     /* the NPC whose kind is shown, or the one of it shown last */
    bool templates = false; /* the list shows the kinds, else the NPCs on the map */
    CharGroup group = CharGroup::Placed;
    char filter[64] = {};
    TomlTable form, base;
    int form_for = -1;
    std::vector<std::string> users; /* who counts on the one the form is for (character_users) */

    /* the next click places this kind (-1: nothing) */
    void arm(int kind, const TomlTable &own = {})
    {
        armed = kind;
        armed_own = own;
    }
    /* the bulk form: the values shown, the keys the user changed, and which NPCs it was made for */
    TomlTable bulk_form;
    std::set<std::string> bulk_touched;
    std::vector<int> bulk_for;
};

/* the form of ui.selected follows the item: made again when the item changed under it (undo, a move) */
void follow_item(ItemUi &ui, const PlacedItem &it);
/* the click a pick waited for: sets the selected item's destination or mine wall to (x, y); false: `err` says why not */
bool finish_pick(Editor &ed, const MapData &map, ItemUi &ui, int x, int y, std::string &err);
/* The fields of the selected item (ui.form against ui.base): with a kind, what may be the item's own, the way to the kind
   and the kind's values to read; without one, every field. True when Apply was pressed. */
bool item_fields(Editor &ed, MapData &map, ItemUi &ui, std::string &message);
/* the selected item's form and its buttons */
ItemPanelResult item_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* the form of the template ui.edit_template: Apply, how many are placed and the way to them, Duplicate */
ItemPanelResult template_panel(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui);
/* the fields of a player that can be set (`form`, made from `base`) as a character's form; true when Apply was pressed */
bool player_fields(const MapData &map, TomlTable &form, const TomlTable &base, const SpriteChoice &choice);
/* the armed NPC's name with its kind's number */
std::string armed_npc_name(const MapData &map, const NpcUi &ui);
/* the selected character's form and its buttons: a placed NPC's place and own values with the way to its kind, or the
   whole record of a kind and of an NPC that is the only one of its kind */
ItemPanelResult npc_panel(Editor &ed, MapData &map, SpriteStore &store, NpcUi &ui, const SpriteChoice &choice);
/* several NPCs at once: the fields they share show their value, the ones that differ say so; what the user changes
   (or adds) is set on all of them when applied, the rest stays as each NPC has it. `npcs` are indices into map.npcs. */
ItemPanelResult npc_bulk_panel(Editor &ed, MapData &map, NpcUi &ui, const std::vector<int> &npcs,
                               const SpriteChoice &choice);
/* the list of item templates, filtered; a click arms one (ui.armed) */
void template_list(const MapData &map, ItemUi &ui);
/* the list of the items placed in the world, filtered by name, number, place or text; a click selects one and asks
   the camera to go to it */
void placed_item_list(const MapData &map, ItemUi &ui);
/* the list of NPCs on the map or of the kinds, filtered; returns the index of the one clicked; a kind is armed too */
int npc_list(const MapData &map, NpcUi &ui, const NumberedSprites &sprites);

#endif
