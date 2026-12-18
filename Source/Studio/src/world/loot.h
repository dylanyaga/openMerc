/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The loot family as a model without a window: what each item driver that hands out items keeps in its data slots,
   and what it can give (every possible prize with its chance), and what is wrong with it. */
#ifndef STUDIO_LOOT_H
#define STUDIO_LOOT_H

#include <string>
#include <utility>
#include <vector>
#include "world/item_family.h"
#include "world/map_data.h"

/* how a driver says what it gives */
enum class LootMode {
    Single, /* one item template (slot 0) */
    Pool,   /* up to ten item templates in slots 0..9, one at random, the list ends at the first 0 */
    Gold,   /* an amount of gold (slot 0) */
    Pile    /* a stone pile: by level, what may be found among thirty finds, and mostly nothing */
};

struct LootKind {
    int driver;
    const char *name;
    const char *what;
    LootMode mode;
    int needs_slot;    /* the item template that must be in hand (a water pot), -1 = none */
    int personal_slot; /* 1 = the item is bound to whoever takes it (a personal chest), -1 = none */
    int walls_slot;    /* the first of the slots that hold mine wall positions (to slot 9), -1 = none */
};

/* every kind, in the order the list shows them */
const LootKind *loot_kinds(int &count);
const LootKind *loot_kind(int driver);

/* one thing a loot item can give */
struct Prize {
    enum class Type {
        Item,
        Gold,
        Nothing
    };
    Type type = Type::Nothing;
    int item = 0;              /* the item template */
    int gold = 0;              /* gold pieces */
    bool random_stats = false; /* helmets and armour from a treasure chest get a random prefix or suffix */
    double chance = 0;         /* 0..1; the prizes of one item add up to 1 */
};

/* the item template numbers a treasure chest picks from (slots 0..9 up to the first 0) */
std::vector<int> pool_templates(const TomlTable &item);
/* the stone pile's finds for a level (0..2): thirty template numbers, some repeated, as the server has them */
const int *pile_finds(int level);
inline constexpr int PILE_LEVELS = 3, PILE_FINDS = 30;
/* a pile has something with chance 1 in this much (the server's own number at luck 0) */
inline constexpr int PILE_ODDS = 6;
/* the mine walls that must stand for it to come back (slots 1..9 of a plain item giver, up to the first 0) */
std::vector<std::pair<int, int>> loot_walls(const TomlTable &item);
/* the template with this number, or nullptr */
const ItemTemplate *item_template_of(const MapData &map, int number);
/* every prize, equal ones added together, most likely first */
std::vector<Prize> prizes(const TomlTable &item);
/* what is wrong, in words (empty: nothing) */
std::vector<std::string> loot_problems(const MapData &map, const TomlTable &item);

#endif
