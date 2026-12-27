/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/item_types.h"

#include <algorithm>
#include "Common/character_codes.h"
#include "Common/flags.h"
#include "world/item_draft.h"
#include "world/item_family.h"
#include "world/loot.h"
#include "world/record_file.h"
#include "world/template_filter.h"

namespace {

int driver_of(const ItemTemplate &t)
{
    return (int)table_int(t.table, "driver");
}

uint64_t flags_of(const ItemTemplate &t)
{
    return (uint64_t)table_int(t.table, "flags");
}

int placement_of(const ItemTemplate &t)
{
    return (int)table_int(t.table, "placement");
}

bool shines(const ItemTemplate &t)
{
    const TomlValue *v = table_find(t.table, "light");

    return v && std::any_of(v->array.begin(), v->array.end(), [](const TomlValue &e) { return e.integer != 0; });
}

bool is_weapon(const ItemTemplate &t, const std::set<int> &)
{
    return flags_of(t) & (IF_WP_SWORD | IF_WP_DAGGER | IF_WP_AXE | IF_WP_STAFF | IF_WP_TWOHAND);
}

bool is_worn(const ItemTemplate &t, const std::set<int> &)
{
    return placement_of(t) && !(placement_of(t) & PL_WEAPON);
}

bool is_consumable(const ItemTemplate &t, const std::set<int> &)
{
    return (flags_of(t) & IF_USEDESTROY) && !driver_of(t);
}

bool is_skill_scroll(const ItemTemplate &t, const std::set<int> &)
{
    return driver_of(t) == IDR_SKILLSCROLL;
}

bool is_attrib_scroll(const ItemTemplate &t, const std::set<int> &)
{
    return driver_of(t) == IDR_ATTRIBSCROLL;
}

bool is_point_scroll(const ItemTemplate &t, const std::set<int> &)
{
    return driver_of(t) >= IDR_HPSCROLL && driver_of(t) <= IDR_MANASCROLL;
}

bool is_key(const ItemTemplate &t, const std::set<int> &keys)
{
    return (flags_of(t) & IF_TAKE) && keys.count(t.number);
}

bool is_door(const ItemTemplate &t, const std::set<int> &)
{
    return driver_of(t) == IDR_DOOR;
}

bool is_light(const ItemTemplate &t, const std::set<int> &)
{
    return !driver_of(t) && shines(t) && (!placement_of(t) || (placement_of(t) & PL_WEAPON));
}

bool is_decoration(const ItemTemplate &t, const std::set<int> &)
{
    /* scenery, with or without a look text (a skeleton in chains): not taken, not used */
    return !driver_of(t) && !shines(t) && !(flags_of(t) & (IF_TAKE | IF_USE | IF_USESPECIAL));
}

const std::vector<ItemType> TYPES = {
        {"Weapon",
         "A sword, dagger, axe or staff",
         is_weapon,
         {{"weapon", "Weapon damage"},
          {"max_damage", "Durability"},
          {"value", "Value"},
          {"min_rank", "Rank needed"},
          {"attrib", "Attribute bonuses"},
          {"skill", "Skill bonuses"}},
         {}},
        {"Armor or jewellery",
         "Anything else that is worn: armor, clothes, shields, rings, amulets",
         is_worn,
         {{"armor", "Armor"},
          {"placement", "Worn on"},
          {"max_damage", "Durability"},
          {"value", "Value"},
          {"hp", "Hitpoints"},
          {"endurance", "Endurance"},
          {"mana", "Mana"},
          {"attrib", "Attribute bonuses"},
          {"skill", "Skill bonuses"}},
         {}},
        {"Potion or food",
         "Used up when used: potions, pills, flowers, fruit",
         is_consumable,
         {{"hp", "Hitpoints"},
          {"endurance", "Endurance"},
          {"mana", "Mana"},
          {"duration", "Lasts (ticks)"},
          {"value", "Value"},
          {"attrib", "Attribute bonuses"},
          {"skill", "Skill bonuses"}},
         {}},
        {"Skill scroll",
         "Reading it raises a skill",
         is_skill_scroll,
         {{"value", "Value"}},
         {{0, "Skill", TypeSlotKind::Skill}, {1, "Only teaches it, cannot raise it", TypeSlotKind::Flag}}},
        {"Attribute scroll",
         "Reading it raises an attribute",
         is_attrib_scroll,
         {{"value", "Value"}},
         {{0, "Attribute", TypeSlotKind::Attrib}}},
        {"Hitpoint, endurance or mana scroll",
         "Reading it raises one of the three",
         is_point_scroll,
         {{"value", "Value"}},
         {{0, "Amount", TypeSlotKind::Number}}},
        {"Key", "Opens the doors that name it", is_key, {{"value", "Value"}}, {}},
        {"Door",
         "Opens and closes; may be locked",
         is_door,
         {},
         {{0, "Key", TypeSlotKind::DoorKey},
          {1, "Locked", TypeSlotKind::Flag},
          {2, "Lock picking difficulty (0 = cannot be picked)", TypeSlotKind::Number},
          {3, "The key is used up", TypeSlotKind::Flag}}},
        {"Light",
         "Torches, candles, lamps",
         is_light,
         {{"light", "Light"}, {"duration", "Lasts (ticks)"}, {"max_age", "Burns for"}, {"value", "Value"}},
         {}},
        {"Decoration", "Walls, trees, furniture, skeletons: can at most be looked at", is_decoration, {}, {}},
};

const std::vector<Placement> PLACEMENTS = {
        {0, "Nowhere (not worn)"},
        {1, "Head"},
        {2, "Neck"},
        {4, "Body"},
        {8, "Arms"},
        {32, "Belt"},
        {64, "Legs"},
        {128, "Feet"},
        {256, "Weapon hand"},
        {512, "Shield"},
        {1024, "Cloak"},
        {4096, "Ring"},
        {2304, "Both hands"},
        {768, "Either hand"},
};

/* the templates some door (a template, or a placed one) is opened by */
std::set<int> door_keys(const MapData &map)
{
    std::set<int> keys;
    const auto add = [&keys](const TomlTable &t) {
        const int d = (int)table_int(t, "driver");

        if (d == IDR_DOOR || d == IDR_INVISDOOR) {
            const int key = (int)item_slot(t, 0);

            if (key > 0 && key < DOOR_KEY_SPECIAL) {
                keys.insert(key);
            }
        }
    };

    for (const ItemTemplate &t : map.item_templates) {
        add(t.table);
    }
    for (const PlacedItem &p : map.items) {
        add(p.table);
    }
    return keys;
}

} // namespace

const std::vector<ItemType> &item_types()
{
    return TYPES;
}

const std::vector<Placement> &placements()
{
    return PLACEMENTS;
}

std::vector<std::vector<int>> item_type_bases(const MapData &map)
{
    const std::set<int> keys = door_keys(map);
    std::vector<std::vector<int>> out(TYPES.size());

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[i];

        /* a plain item with a picture: template 1 is blank */
        if (t.deleted || family_of(t.table) != ItemFamily::Plain || table_first(t.table, "sprite") <= 0) {
            continue;
        }
        for (size_t k = 0; k < TYPES.size(); k++) {
            if (TYPES[k].matches(t, keys)) {
                out[k].push_back((int)i);
            }
        }
    }
    return out;
}

TomlTable plain_draft(const MapData &map, int base)
{
    TomlTable out = map.item_templates[(size_t)base].table;

    for (const char *key : {"current_age", "current_damage", "x", "y", "carried"}) {
        out.erase(std::remove_if(out.begin(), out.end(), [key](const auto &e) { return e.first == key; }), out.end());
    }
    return out;
}

std::vector<std::string> plain_problems(const MapData &map, const ItemType &type, const TomlTable &fields)
{
    std::vector<std::string> out;

    for (const TypeSlot &s : type.slots) {
        const int v = (int)item_slot(fields, (size_t)s.slot);

        if (s.kind == TypeSlotKind::DoorKey && v > 0 && v < DOOR_KEY_SPECIAL && !item_template_of(map, v)) {
            out.push_back("Its key is item " + std::to_string(v) + ", which does not exist.");
        }
    }
    add_look_problems(fields, out);
    return out;
}
