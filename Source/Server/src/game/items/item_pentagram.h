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
 * The pentagram quest's steps that PentagramKind shares with the pentagram
 * tick (item_pentagram.cpp).
 */
#ifndef OPENMERC_ITEMS_ITEM_PENTAGRAM_H
#define OPENMERC_ITEMS_ITEM_PENTAGRAM_H

class Character;
class Item;

void solved_pentagram(Character cn, Item it);
Character spawn_penta_enemy(Item it);
/* a spawner (pentagram, spider web, green ball) is about to spawn: log every guard of its own that lives but is
   in none of its three slots, since nothing replaces or removes such a guard any more */
void report_lost_guards(Item spawner);
/* the guard in a spawner's slot (1 to 3) is missing, dead or no longer its own */
bool guard_missing(Item spawner, int slot);
/* cn stays near the spawner as its guard and does not respawn by itself; false: no room for it, it is gone again */
bool post_guard(Character cn, Item spawner);

#endif
