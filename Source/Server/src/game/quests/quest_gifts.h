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
 * What a quest gives, by the kind of reward: one row for each QuestGift.
 */
#ifndef OPENMERC_QUEST_GIFTS_H
#define OPENMERC_QUEST_GIFTS_H

#include "core/entity/character.h"
#include "Common/quest_data.h"
#include "Common/proto/gen/merc.pb.h"

struct GiftRules {
    void (*give)(Character player, const QuestReward &r);
    /* as the client shows it to this player */
    void (*show)(Character player, const QuestReward &r, merc_QuestGift &out);
    /* the slots of the backpack it needs; nullptr = none */
    int (*slots)(const QuestReward &r) = nullptr;
};

const GiftRules &gift_rules(QuestGift gift);

/* the skill a reward teaches this player: templars learn the second one instead, a Seyan'Du both, one after the other;
   0 = none he does not know already */
int skill_taught(Character player, const QuestReward &r);

#endif
