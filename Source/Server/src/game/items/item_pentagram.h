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

void solved_pentagram(Character cn, int in);
int spawn_penta_enemy(int in);

#endif
