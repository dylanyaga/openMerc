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
#include "Common/flags.h"
#include "world/item_draft.h"
#include "world/item_family.h"
#include "world/loot.h"
#include "world/record_file.h"
#include "world/template_filter.h"

namespace {

#define ITEM_FLAG_BIT(name, bit, meaning) constexpr unsigned long long IF_##name = 1ull << (bit);
ITEM_FLAG_LIST(ITEM_FLAG_BIT)
#undef ITEM_FLAG_BIT

constexpr int PL_WEAPON = 256; /* Server/src/core/gendefs.h: the weapon hand */
constexpr int IDR_DOOR = 2, IDR_SKILLSCROLL = 8, IDR_ATTRIBSCROLL = 10, IDR_HPSCROLL = 11, IDR_MANASCROLL = 13,
              IDR_LOCKEDDOOR = 20;
constexpr int DOOR_KEY_SPECIAL = 65500; /* this and above: no key opens it */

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
         "a sword, dagger, axe or staff",
         is_weapon,
         {{"weapon", "weapon damage"},
          {"max_damage", "durability"},
          {"value", "value"},
          {"min_rank", "rank needed"},
          {"attrib", "attribute bonuses"},
          {"skill", "skill bonuses"}},
         {}},
        {"Armour or jewellery",
         "anything else that is worn: armour, clothes, shields, rings, amulets",
         is_worn,
         {{"armor", "armour"},
          {"placement", "worn on"},
          {"max_damage", "durability"},
          {"value", "value"},
          {"hp", "hitpoints"},
          {"endurance", "endurance"},
          {"mana", "mana"},
          {"attrib", "attribute bonuses"},
          {"skill", "skill bonuses"}},
         {}},
        {"Potion or food",
         "used up when used: potions, pills, flowers, fruit",
         is_consumable,
         {{"hp", "hitpoints"},
          {"endurance", "endurance"},
          {"mana", "mana"},
          {"duration", "lasts (ticks)"},
          {"value", "value"},
          {"attrib", "attribute bonuses"},
          {"skill", "skill bonuses"}},
         {}},
        {"Skill scroll",
         "reading it raises a skill",
         is_skill_scroll,
         {{"value", "value"}},
         {{0, "skill", TypeSlotKind::Skill}, {1, "only teaches it, cannot raise it", TypeSlotKind::Flag}}},
        {"Attribute scroll",
         "reading it raises an attribute",
         is_attrib_scroll,
         {{"value", "value"}},
         {{0, "attribute", TypeSlotKind::Attrib}}},
        {"Hitpoint, endurance or mana scroll",
         "reading it raises one of the three",
         is_point_scroll,
         {{"value", "value"}},
         {{0, "amount", TypeSlotKind::Number}}},
        {"Key", "opens the doors that name it", is_key, {{"value", "value"}}, {}},
        {"Door",
         "opens and closes; may be locked",
         is_door,
         {},
         {{0, "key", TypeSlotKind::DoorKey},
          {1, "locked", TypeSlotKind::Flag},
          {2, "lock picking difficulty (0 = cannot be picked)", TypeSlotKind::Number},
          {3, "the key is used up", TypeSlotKind::Flag}}},
        {"Light",
         "torches, candles, lamps",
         is_light,
         {{"light", "light"}, {"duration", "lasts (ticks)"}, {"max_age", "burns for"}, {"value", "value"}},
         {}},
        {"Decoration", "walls, trees, furniture, skeletons: can at most be looked at", is_decoration, {}, {}},
};

const std::vector<Placement> PLACEMENTS = {
        {0, "nowhere (not worn)"},
        {1, "head"},
        {2, "neck"},
        {4, "body"},
        {8, "arms"},
        {32, "belt"},
        {64, "legs"},
        {128, "feet"},
        {256, "weapon hand"},
        {512, "shield"},
        {1024, "cloak"},
        {4096, "ring"},
        {2304, "both hands"},
        {768, "either hand"},
};

/* the templates some door (a template, or a placed one) is opened by */
std::set<int> door_keys(const MapData &map)
{
    std::set<int> keys;
    const auto add = [&keys](const TomlTable &t) {
        const int d = (int)table_int(t, "driver");

        if (d == IDR_DOOR || d == IDR_LOCKEDDOOR) {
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
            out.push_back("the key, " + std::to_string(v) + ", is not an item template");
        }
    }
    add_look_problems(fields, out);
    return out;
}
