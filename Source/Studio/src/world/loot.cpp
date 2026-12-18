/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/loot.h"

#include <algorithm>
#include <map>
#include "world/spawners.h"

namespace {

constexpr int MAXTITEM = 4548; /* Server/src/core/gendefs.h: item templates are 1..MAXTITEM-1 */

/* Server/src/game/items/kinds/create.cpp stone_pile_use: thirty finds for each level */
const int FINDS[PILE_LEVELS][PILE_FINDS] = {{361, 361, 339, 342, 345, 339, 342, 345, 359, 359, 361, 361, 339, 342, 345,
                                             339, 342, 345, 359, 359, 361, 361, 339, 342, 345, 339, 342, 345, 359, 359},
                                            {361, 361, 361, 340, 343, 346, 371, 371, 371, 371, 361, 361, 361, 340, 343,
                                             346, 371, 371, 371, 371, 361, 361, 361, 340, 343, 346, 371, 371, 371, 371},
                                            {360, 341, 344, 347, 372, 372, 372, 487, 372, 372,
                                             360, 341, 344, 347, 372, 372, 372, 488, 372, 372,
                                             360, 341, 344, 347, 372, 372, 372, 489, 372, 372}};

/* the helmets and armour a treasure chest makes with a random prefix or suffix (create_special_item) */
const int SPECIAL[] = {57, 59, 63, 65, 69, 71, 75, 76, 94, 95, 981, 982};

const LootKind KINDS[] = {
        {driver::CREATEITEM, "Chests and flowers", "hands out its item each time it is used", LootMode::Single, -1, -1,
         1},
        {driver::TREASURECHEST, "Treasure chests", "hands out one item picked at random from its list", LootMode::Pool,
         -1, -1, -1},
        {driver::GOLDCHEST, "Gold chests", "hands out gold", LootMode::Gold, -1, -1, -1},
        {driver::PERSONALCHEST, "Personal chests", "hands out an item that is bound to whoever takes it",
         LootMode::Single, -1, 1, -1},
        {driver::ATTACKTRIGGER, "Silver candles", "hands out its item and calls the guards nearby", LootMode::Single,
         -1, -1, -1},
        {driver::STONEPILE, "Stone piles",
         "is searched once and gone; by its level it may hold a find (usually nothing)", LootMode::Pile, -1, -1, -1},
        {driver::WATERPOT, "Water pots", "hands out an item when the right item is used on it", LootMode::Single, 1, -1,
         -1},
        {driver::STONESWORD, "Sword stones", "hands out its item to someone with strength 100", LootMode::Single, -1,
         -1, -1},
};

} // namespace

const LootKind *loot_kinds(int &count)
{
    count = (int)(sizeof(KINDS) / sizeof(KINDS[0]));
    return KINDS;
}

const LootKind *loot_kind(int d)
{
    for (const LootKind &k : KINDS) {
        if (k.driver == d) {
            return &k;
        }
    }
    return nullptr;
}

std::vector<int> pool_templates(const TomlTable &item)
{
    std::vector<int> out;

    for (size_t s = 0; s < ITEM_SLOTS; s++) {
        if (!item_slot(item, s)) {
            break;
        }
        out.push_back((int)item_slot(item, s));
    }
    return out;
}

const int *pile_finds(int level)
{
    return level >= 0 && level < PILE_LEVELS ? FINDS[level] : nullptr;
}

std::vector<std::pair<int, int>> loot_walls(const TomlTable &item)
{
    std::vector<std::pair<int, int>> out;
    const LootKind *k = loot_kind((int)table_int(item, "driver"));

    /* only the kinds that keep positions there: a treasure chest's slots 1..9 are items to pick from */
    if (!k || k->walls_slot < 0) {
        return out;
    }
    for (size_t s = (size_t)k->walls_slot; s < ITEM_SLOTS; s++) {
        if (!item_slot(item, s)) {
            break;
        }
        out.push_back(decode_position((int)item_slot(item, s)));
    }
    return out;
}

const ItemTemplate *item_template_of(const MapData &map, int number)
{
    if (number <= 0) {
        return nullptr;
    }
    /* the files are read in name order, so the numbers are sorted; a template added since is last */
    const auto &v = map.item_templates;
    const auto at =
            std::lower_bound(v.begin(), v.end(), number, [](const ItemTemplate &t, int n) { return t.number < n; });

    if (at != v.end() && at->number == number && !at->deleted) {
        return &*at;
    }
    for (const ItemTemplate &t : v) {
        if (t.number == number && !t.deleted) {
            return &t;
        }
    }
    return nullptr;
}

namespace {

bool is_special(int number)
{
    return std::find(std::begin(SPECIAL), std::end(SPECIAL), number) != std::end(SPECIAL);
}

} // namespace

std::vector<Prize> prizes(const TomlTable &item)
{
    std::vector<Prize> out;
    const LootKind *k = loot_kind((int)table_int(item, "driver"));

    if (!k) {
        return out;
    }
    auto add_item = [&](int n, double chance, bool special) {
        for (Prize &p : out) {
            if (p.type == Prize::Type::Item && p.item == n) {
                p.chance += chance;
                return;
            }
        }
        Prize p;

        p.type = n > 0 && n < MAXTITEM ? Prize::Type::Item : Prize::Type::Nothing;
        p.item = n;
        p.random_stats = special && is_special(n);
        p.chance = chance;
        out.push_back(p);
    };
    switch (k->mode) {
    case LootMode::Single: {
        const int n = (int)item_slot(item, 0);

        add_item(n, 1.0, false);
        break;
    }
    case LootMode::Pool: {
        const std::vector<int> pool = pool_templates(item);

        for (int n : pool) {
            add_item(n, 1.0 / (double)pool.size(), true);
        }
        break;
    }
    case LootMode::Gold: {
        Prize p;

        p.type = Prize::Type::Gold;
        p.gold = (int)item_slot(item, 0);
        p.chance = 1.0;
        out.push_back(p);
        break;
    }
    case LootMode::Pile: {
        const int *finds = pile_finds((int)item_slot(item, 2));

        if (finds) {
            for (int i = 0; i < PILE_FINDS; i++) {
                add_item(finds[i], 1.0 / PILE_ODDS / PILE_FINDS, false);
            }
        }
        Prize none;

        none.chance = finds ? 1.0 - 1.0 / PILE_ODDS : 1.0;
        out.push_back(none);
        break;
    }
    }
    std::stable_sort(out.begin(), out.end(), [](const Prize &a, const Prize &b) { return a.chance > b.chance; });
    return out;
}

std::vector<std::string> loot_problems(const MapData &map, const TomlTable &item)
{
    std::vector<std::string> out;
    const LootKind *k = loot_kind((int)table_int(item, "driver"));

    if (!k) {
        return out;
    }
    auto check = [&](int n, const char *what) {
        if (n > 0 && !item_template_of(map, n)) {
            out.push_back(std::string(what) + " " + std::to_string(n) + " is not an item template");
        }
    };
    switch (k->mode) {
    case LootMode::Single:
        if (item_slot(item, 0) <= 0) {
            out.push_back("it hands out nothing: no item is set");
        }
        check((int)item_slot(item, 0), "the item it hands out,");
        break;
    case LootMode::Pool:
        if (pool_templates(item).empty()) {
            out.push_back("its list is empty, so it is always empty");
        }
        for (int n : pool_templates(item)) {
            check(n, "a listed item,");
        }
        break;
    case LootMode::Gold:
        if (item_slot(item, 0) <= 0) {
            out.push_back("it hands out no gold");
        }
        break;
    case LootMode::Pile:
        if (!pile_finds((int)item_slot(item, 2))) {
            out.push_back("its level is " + std::to_string(item_slot(item, 2)) +
                          ": only 0, 1 and 2 are known, so it never holds anything");
        }
        break;
    }
    if (k->needs_slot >= 0) {
        if (item_slot(item, (size_t)k->needs_slot) <= 0) {
            out.push_back("no item is set that it needs in the hand");
        }
        check((int)item_slot(item, (size_t)k->needs_slot), "the item it needs,");
    }
    return out;
}
