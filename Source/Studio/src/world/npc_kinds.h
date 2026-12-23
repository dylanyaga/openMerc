/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The kinds of NPCs as the lists and forms tell of them, without a window. */
#ifndef STUDIO_NPC_KINDS_H
#define STUDIO_NPC_KINDS_H

#include <map>
#include <set>
#include <string>
#include <vector>
#include "world/map_data.h"

/* how many NPCs are placed of each kind, by the kind's number */
std::map<int, int> placed_counts(const MapData &map);
/* the areas the kind's NPCs stand in, the one with the most first: "21 in Gargoyle Labyrinth; 2 in Aston"; "" when none is in
   a named one */
std::string kind_areas(const MapData &map, int number);
/* who else counts on this character, by its number: the game's code, spawners, other NPCs. A line each; the character
   can go only when there is none. */
std::vector<std::string> character_users(const MapData &map, int number);

/* what to say when these NPCs (indices into map.npcs) are taken off the map: who counted on them; "" when nobody did */
std::string missed_note(const MapData &map, const std::set<int> &off);

/* a field the form of a placed NPC shows: its place and what may be its own */
bool npc_own_or_place(const std::string &key);
/* a field that means nothing in a character's form: the game sets it itself */
bool npc_field_hidden(const std::string &key);

#endif
