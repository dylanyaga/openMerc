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
        {IDR_PENTAGRAM, ItemFamily::Pentagram},    {IDR_TELEPORT, ItemFamily::Portal},
        {IDR_LABYRINTH, ItemFamily::Portal},       {IDR_LADDER, ItemFamily::Portal},
        {IDR_LAB13GATE1, ItemFamily::Portal},      {IDR_LAB13GATE2, ItemFamily::Portal},
        {IDR_SEYANPORTAL, ItemFamily::Portal},     {IDR_TELEPORT3, ItemFamily::Portal},
        {IDR_ARENAGATE, ItemFamily::Portal},       {IDR_FLOORPORTAL, ItemFamily::Portal},
        {IDR_LAB8MONEYSHRINE, ItemFamily::Portal}, {IDR_CRYSTAL, ItemFamily::Spawner},
        {IDR_SPAWN, ItemFamily::Spawner},          {IDR_SKULL, ItemFamily::Spawner},
        {IDR_GRAVE, ItemFamily::Spawner},          {IDR_SPIDERWEB, ItemFamily::Spawner},
        {IDR_PRISONER, ItemFamily::Spawner},       {IDR_GREENBALL, ItemFamily::Spawner},
        {IDR_CREATEITEM, ItemFamily::Loot},        {IDR_STONESWORD, ItemFamily::Loot},
        {IDR_WATERPOT, ItemFamily::Loot},          {IDR_TREASURECHEST, ItemFamily::Loot},
        {IDR_PERSONALCHEST, ItemFamily::Loot},     {IDR_ATTACKTRIGGER, ItemFamily::Loot},
        {IDR_GOLDCHEST, ItemFamily::Loot},         {IDR_EXPLORERPOINT, ItemFamily::Pole},
        {IDR_SEYANSHRINE, ItemFamily::Shrine},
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
