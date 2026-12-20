/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/spawners.h"

#include "world/spawn_templates.h"

namespace {

constexpr int DRIVER_MINEWALLFAST = 26;

const SpawnSlot SPAWN_SLOTS[] = {{1, "item it needs in the hand (none = 0)", SlotKind::ItemTemplate},
                                 {2, "character it calls up", SlotKind::CharTemplate}};
const SpawnSlot SKULL_SLOTS[] = {{0, "group", SlotKind::Group},
                                 {1, "character it spawns", SlotKind::CharTemplate},
                                 {2, "most of the group alive at once", SlotKind::Count}};
const SpawnSlot GRAVE_SLOTS[] = {{0, "the last one it spawned (the server's)", SlotKind::Runtime}};
const SpawnSlot CRYSTAL_SLOTS[] = {{0, "group", SlotKind::Group}, {1, "how many it keeps alive", SlotKind::Count}};
const SpawnSlot PRISONER_SLOTS[] = {{0, "character it creates", SlotKind::CharTemplate}};
const SpawnSlot WEB_SLOTS[] = {{1, "guard 1 (the server's)", SlotKind::Runtime},
                               {2, "guard 2 (the server's)", SlotKind::Runtime},
                               {3, "guard 3 (the server's)", SlotKind::Runtime},
                               {7, "guards it keeps", SlotKind::Guards},
                               {8, "seconds until a missing one is replaced", SlotKind::Seconds}};
const SpawnSlot BALL_SLOTS[] = {{0, "greenling 0-6, if the spawn list is empty", SlotKind::Kind},
                                {1, "guard 1 (the server's)", SlotKind::Runtime},
                                {2, "guard 2 (the server's)", SlotKind::Runtime},
                                {3, "guard 3 (the server's)", SlotKind::Runtime},
                                {7, "guards it keeps", SlotKind::Guards},
                                {8, "seconds until a missing one is replaced", SlotKind::Seconds}};

#define SLOTS(a) a, (int)(sizeof(a) / sizeof(a[0]))

const SpawnerKind KINDS[] = {
        {driver::SPAWN, "Skulls and candles", "calls up a character when it is used (it may ask for an item)",
         Appears::AtTemplate, SLOTS(SPAWN_SLOTS), -1, 0},
        {driver::SKULL, "Mine skulls",
         "keeps a group of characters alive next to it while its mine walls stand, up to a number", Appears::NextToItem,
         SLOTS(SKULL_SLOTS), 3, 0},
        {driver::GRAVE, "Graves", "spawns an undead next to it, and another once that one is dead", Appears::NextToItem,
         SLOTS(GRAVE_SLOTS), -1, 5},
        {driver::CRYSTAL, "Green crystals", "keeps a number of random dungeon monsters of its group alive",
         Appears::NextToItem, SLOTS(CRYSTAL_SLOTS), -1, 5},
        {driver::PRISONER, "Prisoners", "creates a character when it is used", Appears::NextToItem,
         SLOTS(PRISONER_SLOTS), -1, 0},
        {driver::SPIDERWEB, "Spider webs", "keeps up to three spiders around it", Appears::NextToItem, SLOTS(WEB_SLOTS),
         -1, 3},
        {driver::GREENBALL, "Green balls", "keeps up to three greenlings of its kind around it", Appears::NextToItem,
         SLOTS(BALL_SLOTS), -1, 3},
};

} // namespace

const SpawnerKind *spawner_kinds(int &count)
{
    count = (int)(sizeof(KINDS) / sizeof(KINDS[0]));
    return KINDS;
}

const SpawnerKind *spawner_kind(int d)
{
    for (const SpawnerKind &k : KINDS) {
        if (k.driver == d) {
            return &k;
        }
    }
    return nullptr;
}

int encode_position(int x, int y)
{
    return x + y * MAP_SIZE;
}

std::pair<int, int> decode_position(int stored)
{
    return {stored % MAP_SIZE, stored / MAP_SIZE};
}

std::vector<int> chosen_templates(const TomlTable &item)
{
    const SpawnerKind *k = spawner_kind((int)table_int(item, "driver"));
    std::vector<int> out;

    if (!k || !k->choices) {
        return out;
    }
    for (int i = 0; i < k->choices; i++) {
        const int v = (int)item_slot(item, (size_t)(CHOICE_FIRST_SLOT + i));

        if (v > 0) {
            out.push_back(v);
        }
    }
    return out;
}

void set_chosen_templates(TomlTable &item, const std::vector<int> &numbers)
{
    const SpawnerKind *k = spawner_kind((int)table_int(item, "driver"));

    for (int i = 0; k && i < k->choices; i++) {
        set_item_slot(item, (size_t)(CHOICE_FIRST_SLOT + i), i < (int)numbers.size() ? numbers[(size_t)i] : 0);
    }
}

std::vector<int> spawned_templates(const TomlTable &item)
{
    if (const std::vector<int> chosen = chosen_templates(item); !chosen.empty()) {
        return chosen;
    }
    switch (table_int(item, "driver")) {
    case driver::SPAWN:
        return {(int)item_slot(item, 2)};
    case driver::SKULL:
        return {(int)item_slot(item, 1)};
    case driver::PRISONER:
        return {(int)item_slot(item, 0)};
    case driver::GRAVE:
        return {CT_UNDEAD};
    case driver::SPIDERWEB:
        return {CT_SPIDER1ST, CT_SPIDER1ST + 1, CT_SPIDER1ST + 2};
    case driver::GREENBALL:
        return {CT_GREENLING1ST + (int)item_slot(item, 0)};
    default:
        return {};
    }
}

std::vector<std::pair<int, int>> mine_wall_tiles(const TomlTable &item)
{
    std::vector<std::pair<int, int>> out;

    if (table_int(item, "driver") != driver::SKULL) {
        return out;
    }
    for (size_t slot = 3; slot < ITEM_SLOTS; slot++) {
        const int v = (int)item_slot(item, slot);

        if (v == 0) {
            break;
        }
        out.push_back(decode_position(v));
    }
    return out;
}

bool mine_wall_stands(const MapData &map, int x, int y)
{
    const int it = MapData::inside(x, y) ? map.item_at(x, y) : -1;

    return it >= 0 && table_int(map.items[(size_t)it].table, "driver") == DRIVER_MINEWALLFAST;
}

const Npc *char_template(const MapData &map, int number)
{
    for (const Npc &n : map.npcs) {
        if (n.number == number && !n.deleted) {
            return &n;
        }
    }
    return nullptr;
}

int template_group(const Npc &n)
{
    return (int)table_int(n.table, "group");
}

bool spawn_place(const MapData &map, const TomlTable &item, int &x, int &y)
{
    const SpawnerKind *k = spawner_kind((int)table_int(item, "driver"));

    if (!k || k->appears != Appears::AtTemplate) {
        return false;
    }
    for (int nr : spawned_templates(item)) {
        const Npc *n = char_template(map, nr);

        if (n && n->x > 0) {
            x = n->x;
            y = n->y;
            return true;
        }
    }
    return false;
}

std::vector<std::string> spawner_problems(const MapData &map, const TomlTable &item)
{
    std::vector<std::string> out;
    const SpawnerKind *k = spawner_kind((int)table_int(item, "driver"));

    if (!k) {
        return out;
    }
    for (int i = 0; i < k->slot_count; i++) {
        const SpawnSlot &s = k->slots[i];

        if (s.kind == SlotKind::CharTemplate && !char_template(map, (int)item_slot(item, (size_t)s.slot))) {
            out.push_back("no character template " + std::to_string(item_slot(item, (size_t)s.slot)));
        }
        if (s.kind == SlotKind::ItemTemplate && item_slot(item, (size_t)s.slot)) {
            bool found = false;

            for (const ItemTemplate &t : map.item_templates) {
                found |= !t.deleted && t.number == item_slot(item, (size_t)s.slot);
            }
            if (!found) {
                out.push_back("no item template " + std::to_string(item_slot(item, (size_t)s.slot)));
            }
        }
    }
    for (int nr : chosen_templates(item)) {
        if (!char_template(map, nr)) {
            out.push_back("no character template " + std::to_string(nr));
        }
    }
    if (k->driver == driver::SKULL) {
        const Npc *n = char_template(map, (int)item_slot(item, 1));

        if (n && template_group(*n) != item_slot(item, 0)) {
            out.push_back("the character is in group " + std::to_string(template_group(*n)) + ", not " +
                          std::to_string(item_slot(item, 0)) + ": the skull cannot count what it spawned");
        }
    }
    if (k->driver == driver::SPAWN && !char_template(map, (int)item_slot(item, 2))) {
        out.push_back("it calls up nothing");
    }
    return out;
}
