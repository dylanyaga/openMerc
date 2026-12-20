/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The kinds of plain item the "add a new item" wizard knows, without a window: which existing templates are of a
   kind (what a new one can start from), which record fields and data slots its settings are, and what is wrong with
   a draft. */
#ifndef STUDIO_ITEM_TYPES_H
#define STUDIO_ITEM_TYPES_H

#include <set>
#include <string>
#include <vector>
#include "world/map_data.h"

/* how a data slot is chosen */
enum class TypeSlotKind {
    Skill,  /* a skill, by name */
    Attrib, /* an attribute, by name */
    Number, /* a number */
    Flag,   /* 0 or 1 */
    DoorKey /* the item template that opens the door, none, or no key at all */
};

struct TypeSlot {
    int slot;
    const char *label;
    TypeSlotKind kind;
};

/* a record field shown in the settings */
struct TypeField {
    const char *key;
    const char *label;
};

struct ItemType {
    const char *name;
    const char *what;
    /* `keys` = the item templates some door is opened by */
    bool (*matches)(const ItemTemplate &t, const std::set<int> &keys);
    std::vector<TypeField> fields;
    std::vector<TypeSlot> slots;
};

/* every type, in the order the list shows them */
const std::vector<ItemType> &item_types();
/* the item templates (indices into map.item_templates) of each type, by number; in the order of item_types() */
std::vector<std::vector<int>> item_type_bases(const MapData &map);
/* a new item's fields, taken from template `base` without the wear and place of one that has been used */
TomlTable plain_draft(const MapData &map, int base);
/* what is missing or wrong, in words (empty: it can be made) */
std::vector<std::string> plain_problems(const MapData &map, const ItemType &type, const TomlTable &fields);
/* a placement value (PL_*) with its name */
struct Placement {
    int value;
    const char *name;
};
const std::vector<Placement> &placements();

#endif
