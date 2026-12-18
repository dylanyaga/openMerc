/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/item_family.h"

#include <algorithm>

namespace {

struct Member {
    int driver;
    ItemFamily family;
};

/* every driver that is not plain */
const Member MEMBERS[] = {
        {driver::PENTAGRAM, ItemFamily::Pentagram},    {driver::TELEPORT, ItemFamily::Portal},
        {driver::LABYRINTH, ItemFamily::Portal},       {driver::LADDER, ItemFamily::Portal},
        {driver::LAB13GATE1, ItemFamily::Portal},      {driver::LAB13GATE2, ItemFamily::Portal},
        {driver::SEYANPORTAL, ItemFamily::Portal},     {driver::TELEPORT3, ItemFamily::Portal},
        {driver::ARENAGATE, ItemFamily::Portal},       {driver::FLOORPORTAL, ItemFamily::Portal},
        {driver::LAB8MONEYSHRINE, ItemFamily::Portal}, {driver::CRYSTAL, ItemFamily::Spawner},
        {driver::SPAWN, ItemFamily::Spawner},          {driver::SKULL, ItemFamily::Spawner},
        {driver::GRAVE, ItemFamily::Spawner},          {driver::SPIDERWEB, ItemFamily::Spawner},
        {driver::PRISONER, ItemFamily::Spawner},       {driver::GREENBALL, ItemFamily::Spawner},
        {driver::CREATEITEM, ItemFamily::Loot},        {driver::STONESWORD, ItemFamily::Loot},
        {driver::WATERPOT, ItemFamily::Loot},          {driver::TREASURECHEST, ItemFamily::Loot},
        {driver::PERSONALCHEST, ItemFamily::Loot},     {driver::ATTACKTRIGGER, ItemFamily::Loot},
        {driver::GOLDCHEST, ItemFamily::Loot},         {driver::EXPLORERPOINT, ItemFamily::Pole},
        {driver::SEYANSHRINE, ItemFamily::Shrine},
};

} // namespace

ItemFamily family_of_driver(int d)
{
    for (const Member &m : MEMBERS) {
        if (m.driver == d) {
            return m.family;
        }
    }
    return ItemFamily::Plain;
}

ItemFamily family_of(const TomlTable &item)
{
    return family_of_driver((int)table_int(item, "driver"));
}

const char *family_name(ItemFamily f)
{
    switch (f) {
    case ItemFamily::Plain:
        return "items";
    case ItemFamily::Pentagram:
        return "pentagrams";
    case ItemFamily::Portal:
        return "portals";
    case ItemFamily::Spawner:
        return "spawners";
    case ItemFamily::Loot:
        return "loot";
    case ItemFamily::Pole:
        return "poles";
    case ItemFamily::Shrine:
        return "shrines";
    }
    return "";
}

int64_t item_slot(const TomlTable &item, size_t slot)
{
    const TomlValue *d = table_find(item, "data");

    return d && d->type == TomlValue::Type::array && slot < d->array.size() ? d->array[slot].integer : 0;
}

void set_item_slot(TomlTable &item, size_t slot, int64_t v)
{
    TomlValue d;
    const TomlValue *old = table_find(item, "data");

    if (old && old->type == TomlValue::Type::array) {
        d = *old;
    }
    d.type = TomlValue::Type::array;
    while (d.array.size() < ITEM_SLOTS) {
        d.array.push_back(int_value(0));
    }
    d.array[slot] = int_value(v);
    table_set(item, "data", d);
}
