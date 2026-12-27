/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The item functions outside the item kinds (those live in files by theme in
 * game/items/kinds/, kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_H
#define OPENMERC_ITEMS_H

#include "Common/game_tables.h"
#include "game/items/kinds/item_kind.h"

struct Stat;

/* the pentagram tick (item_pentagram.cpp), run by ItemTicker::expire_row() */
void pentagram(Item it);

/* a random "special" item made from a kind of armour: a random prefix (Shining,
   Godly) and suffix (of the Lion, ...) add light or attribute bonuses
   (item_create.cpp; treasure chests) */
Item create_special_item(const SpecialArmor &kind);

/* a new soulstone that holds so much experience, in nobody's hands yet; none when there is no room for an item
   (crafting.cpp) */
Item make_soulstone(int exp);

/* a Seyan'Du sword becomes the void sword where it is: it belongs to nobody (any more), or its owner gets a new one
   (item_tick.cpp) */
void make_void(Item sword);

/* opens or shuts a door: its sound, and what gets through it from now on (kinds/doors.cpp) */
void swing_door(Item door, bool open);

/* (from the old funcs.h) */
int sub_door_driver(Item door);
/* one of the character templates a spawner was given in its choice slots, or 0: it keeps the built-in ones */
int chosen_spawn_template(Item spawner);

#endif
