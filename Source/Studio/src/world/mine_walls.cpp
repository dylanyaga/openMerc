/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/mine_walls.h"

#include "world/item_family.h"
#include "world/loot.h"
#include "world/spawners.h"

namespace {

constexpr int DRIVER_MINEWALLFAST = 26;

} // namespace

int encode_position(int x, int y)
{
    return x + y * MAP_SIZE;
}

std::pair<int, int> decode_position(int stored)
{
    return {stored % MAP_SIZE, stored / MAP_SIZE};
}

int mine_walls_slot(int driver)
{
    if (const SpawnerKind *k = spawner_kind(driver)) {
        return k->position_slot;
    }
    const LootKind *k = loot_kind(driver);

    return k ? k->walls_slot : -1;
}

std::vector<std::pair<int, int>> mine_walls(const TomlTable &item)
{
    std::vector<std::pair<int, int>> out;
    const int first = mine_walls_slot((int)table_int(item, "driver"));

    for (int slot = first; first >= 0 && slot < (int)ITEM_SLOTS && item_slot(item, (size_t)slot); slot++) {
        out.push_back(decode_position((int)item_slot(item, (size_t)slot)));
    }
    return out;
}

void set_mine_walls(TomlTable &item, const std::vector<std::pair<int, int>> &walls)
{
    const int first = mine_walls_slot((int)table_int(item, "driver"));

    for (int slot = first; first >= 0 && slot < (int)ITEM_SLOTS; slot++) {
        const size_t i = (size_t)(slot - first);

        set_item_slot(item, (size_t)slot, i < walls.size() ? encode_position(walls[i].first, walls[i].second) : 0);
    }
}

bool mine_wall_stands(const MapData &map, int x, int y)
{
    const int it = MapData::inside(x, y) ? map.item_at(x, y) : -1;

    return it >= 0 && table_int(map.items[(size_t)it].table, "driver") == DRIVER_MINEWALLFAST;
}
