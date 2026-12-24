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
 * What a player is shown of the quests, and what he does with them there (the messages: Common/proto/merc.proto).
 */
#ifndef OPENMERC_QUEST_VIEW_H
#define OPENMERC_QUEST_VIEW_H

#include "core/entity/character.h"
#include "Common/proto/gen/merc.pb.h"

struct Connection;

/* he talks to an NPC (by looking at it): its quests for him, one at once as its page, several as a list; false = it has
   none, or it is too far away */
bool talk_about_quests(Character player, Character npc);
/* the same with a merchant: he is asked first whether he wants to shop or to talk about quests; false = it has no quest
   for him, the shop can open at once */
bool ask_shop_or_quests(Character player, Character merchant);
/* he gives it something one of his quests here wants: that quest's page; false = none does */
bool quest_wants(Character player, Character npc, int item_template);
/* what he has open at this NPC, its quests or its shop, closes */
void send_close(Character player, Character npc);
/* what the client asks for */
void quest_act(Character player, const merc_QuestAct &act);

/* once a tick: what changed in his quest log, and the window closes when he is no longer near who he talks to */
void sync_quests(Connection &c);

#endif
