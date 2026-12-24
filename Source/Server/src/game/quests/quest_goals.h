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
 * What there is to do in a quest, by the kind of objective: one row for each QuestGoal.
 */
#ifndef OPENMERC_QUEST_GOALS_H
#define OPENMERC_QUEST_GOALS_H

#include "core/entity/character.h"
#include "Common/quest_data.h"

struct GoalRules {
    /* how much of it the player has, of o.count; counted: what the log has counted for it */
    int (*have)(Character player, const QuestObjective &o, int counted);
    /* the quest is completed: what is handed in leaves the player; nullptr = nothing is */
    void (*hand_in)(Character player, const QuestObjective &o) = nullptr;
    /* whether this death counts for it; nullptr = none does */
    bool (*counts_death)(const QuestObjective &o, Character victim) = nullptr;
    /* the item to get, a template: the quest window shows its picture; nullptr = there is none */
    int (*item)(const QuestObjective &o) = nullptr;
    /* the item is there only for players on the quest (quest_items.h) */
    bool personal = false;
    /* the player gets it when he takes the quest */
    bool given = false;
    /* whether a talk with this NPC counts for it; nullptr = none does */
    bool (*counts_talk)(const QuestObjective &o, Character npc) = nullptr;
    /* whether it is reached where the player stands; nullptr = it has no such place */
    bool (*counts_place)(const QuestObjective &o, Character player) = nullptr;
    /* the player uses its things: his count has a bit for each */
    bool of_things = false;
};

/* the character is one of those an objective names, and where it wants them */
bool who_fits(const QuestObjective &o, Character who);

const GoalRules &goal_rules(QuestGoal goal);

/* what the player has of an item in the backpack (not worn, not in the hand) */
int carried_of(Character player, int item_template);

#endif
