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
 * Quest items (IDR_QUESTITEM): what a quest asks to collect. One exists only for a player on that quest: it is made when
 * he, or someone of his group, kills who has it, or when he searches the chest it is in; nobody else sees it, he can't
 * give it away, and it goes with the quest. Which quest it is for the book says (QuestBook::collecting).
 */
#ifndef OPENMERC_QUEST_ITEMS_H
#define OPENMERC_QUEST_ITEMS_H

#include "core/entity/character.h"
#include "Common/quest_data.h"

/* killer killed victim, who left this body: into it goes one for each who shares the kill and lacks it. Without room in
   it he gets it at once. The ordinary item a quest's stands for (instead_of) is not in it when the killer is on that
   quest: the grave is his */
void quest_loot(Character killer, Character victim, Character body);
/* he takes this quest: he gets what he is to deliver (there is room for it) */
void give_parcels(Character player, const Quest &quest);
/* the player uses a container: he finds what is in it for his quests, whether it is open or not. True = something */
bool quest_search(Character player, Item container);
/* a quest item he needs no more of: several graves can hold one for him before he has searched the first */
bool quest_item_spare(Character player, Item it);
/* he took this: if it is a quest item, he is told how far he is */
void quest_item_taken(Character player, Item it);
/* every quest item goes whose player is not on its quest (any more), wherever it is */
void sweep_quest_items();

#endif
