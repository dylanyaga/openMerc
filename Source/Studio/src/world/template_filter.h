/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The groups the template lists are cut into (the server's web editor has the same lists), so a template is found
   among thousands: characters by what they are, items by what they do. */
#pragma once

#include <vector>
#include "world/map_data.h"

enum class CharGroup {
    All,
    Monsters,    /* Grolms, gargoyles, ice gargoyles */
    NonMonsters, /* not of the monster kindred */
    Named,       /* people with a name of their own: not a monster, not a generic Guard or Janitor */
    Good         /* not a monster and not evil (alignment 0 and up) */
};
inline constexpr int CHAR_GROUPS = 5;
const char *char_group_name(CharGroup g);
bool in_char_group(const Npc &n, CharGroup g);

/* A fixture is an item template nobody can take, look at or use: a wall, a tree, a table. */
bool is_fixture(const ItemTemplate &t);

enum class ItemGroup {
    All,
    Fixtures, /* what build mode puts in the map as an object */
    Objects   /* everything else: placed as items */
};
inline constexpr int ITEM_GROUPS = 3;
const char *item_group_name(ItemGroup g);
/* `driver` -1 = any, else only templates of that item driver */
bool in_item_group(const ItemTemplate &t, ItemGroup g, int driver);
/* the drivers some template uses, by number (0 = none is left out) */
std::vector<int> drivers_in_use(const std::vector<ItemTemplate> &templates);
