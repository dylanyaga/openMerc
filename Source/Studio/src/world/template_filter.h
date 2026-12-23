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

#include <cstdint>
#include <string>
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

/* A ready-made object: a fixture with a picture. It is painted into the tiles' foreground (Terrain), with the flags it
   blocks the way and the sight with; the item lists leave it out. */
bool is_object(const ItemTemplate &t);
/* those two flags, as a tile has them */
uint32_t object_flags(const ItemTemplate &t);
/* the ready-made objects whose name or number the text finds (empty: all), as indices, by name */
std::vector<int> object_templates(const MapData &map, const std::string &want);

/* the drivers some template uses, by number (0 = none is left out) */
std::vector<int> drivers_in_use(const std::vector<ItemTemplate> &templates);
