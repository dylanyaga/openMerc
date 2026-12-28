/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The quests as content holds them (Server/content/quests): who gives one, what it asks for and what it is worth.
   Shared by the server (game().quests) and Studio; quest_text.h reads and writes the files. */
#pragma once

#include <string>
#include <vector>

inline constexpr int QUEST_NUMBER_MAX = 9999;
inline constexpr int QUEST_AMOUNT_MAX = 1000000000; /* any number in a row of what it asks for or gives */
inline constexpr size_t QUEST_TITLE_MAX = 40;       /* bytes of a title and of an objective's line */
inline constexpr size_t QUEST_TEXT_MAX = 1500;      /* bytes of one of its texts */
inline constexpr size_t QUEST_OBJECTIVES_MAX = 8;   /* also the most rewards, and the most to choose from */

enum class QuestGoal {
    kill,    /* characters: of a kind, one placed NPC, a monster class or a group, anywhere or in an area */
    bring,   /* ordinary items, taken out of the backpack when the quest is completed */
    collect, /* quest items (IDR_QUESTITEM): in the graves of such characters or in chests, for those on the quest only */
    deliver, /* a quest item the player gets when he takes the quest, for the NPC it ends with */
    talk,    /* look at an NPC */
    explore, /* be in an area */
    use,     /* use placed items, each of them once; with something in the hand if wanted */
    points   /* points earned with the Cityguard, spent when the quest is completed */
};

/* what it asks for are quest items: there for its player only, and each kind of them for one objective of one quest */
constexpr bool is_quest_items(QuestGoal goal)
{
    return goal == QuestGoal::collect || goal == QuestGoal::deliver;
}

inline constexpr size_t QUEST_THINGS_MAX = 31; /* which of them were used is a bit for each in the player's count */

struct QuestObjective {
    QuestGoal goal = QuestGoal::kill;
    std::string text; /* the line in the quest log, "Thieves killed" */
    int count = 1;
    int item = 0;            /* what to bring, collect or deliver, or what to use a thing with (an item template) */
    std::vector<int> kinds;  /* who counts: any of these kinds (character templates) */
    std::vector<int> npcs;   /* or any of these placed NPCs */
    int monster_class = 0;   /* or this monster class */
    int group = 0;           /* or this group */
    std::string area;        /* only there: the name of an area (areas.toml); empty = anywhere */
    std::vector<int> things; /* placed items: the chests that hold a quest item, or what is to be used */
    int chance = 100;        /* percent: how often one of those who count has it */
    int instead_of = 0;      /* the ordinary item (a template) that nobody on the quest finds in their graves */

    bool operator==(const QuestObjective &) const = default;
};

enum class QuestGift {
    exp,    /* amount */
    gold,   /* amount, in silver */
    item,   /* what = the item template, amount = how many */
    skill,  /* what = the skill; amount = what templars learn instead, and a Seyan'Du after it (0 = nothing) */
    points, /* amount: with the Cityguard */
    lesson  /* amount: experience for so many points, by what a point is worth to the player */
};

struct QuestReward {
    QuestGift gift = QuestGift::exp;
    int what = 0, amount = 0;

    bool operator==(const QuestReward &) const = default;
};

enum class QuestRepeat {
    never,
    always,
    hours,       /* again so many hours after it was done */
    until_known, /* as long as there is a skill in it the player has not learned; once when he knows them all */
    trade        /* always, and settled on the spot: nothing to take on, nothing in the quest log */
};

struct Quest {
    int number = 0;
    std::string title;
    int giver = 0, ender = 0;  /* placed NPCs: who offers it, who takes it back (often the same) */
    int rank = 0;              /* the rank it is meant for */
    int least_rank = 0;        /* not offered below it */
    std::vector<int> after;    /* quests that must be done before */
    std::vector<int> not_with; /* quests that rule it out, done or under way */
    QuestRepeat repeat = QuestRepeat::never;
    int repeat_hours = 0;
    std::string offer, underway, done; /* what the NPC says: offering it, asked in between, when all is done */
    std::vector<QuestObjective> objectives;
    std::vector<QuestReward> rewards; /* all of these */
    std::vector<QuestReward> choice;  /* and one of these */

    bool operator==(const Quest &) const = default;
};
