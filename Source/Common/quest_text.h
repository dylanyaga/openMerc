/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The quest files, "NNNN-name.toml": their text and their reading, as dump-content and load-content (and Studio) do it.
   What else the content holds is the caller's: it says which numbers exist and what they are called. */
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Common/quest_data.h"
#include "Common/toml.h"

struct QuestWorld {
    std::function<bool(int)> npc;                  /* is there a placed NPC of this number */
    std::function<bool(int)> kind;                 /* a kind of character */
    std::function<bool(int)> item;                 /* an item template, but no quest item */
    std::function<bool(int)> quest_item;           /* one that is (IDR_QUESTITEM) */
    std::function<bool(int)> placed_item;          /* a placed item of this number that can be used */
    std::function<bool(const std::string &)> area; /* an area of this name */
    /* names for the comments (writing only) */
    std::function<std::string(int)> character_name, item_name;
};

/* a world that has whatever is asked for and calls nothing by name: for texts whose numbers are checked elsewhere */
QuestWorld any_quest_world();

std::string quest_toml(const Quest &q, const QuestWorld &world);
/* "0007-the-stolen-amulet.toml" */
std::string quest_file_name(const Quest &q);

/* what an objective of this type may say besides its line and how many: a key of its row, "kind", "area" ... */
bool quest_goal_takes(QuestGoal goal, const std::string &key);

/* one file's quest; false with the reason in `err` */
bool quest_from_toml(const TomlTable &t, int number, const QuestWorld &world, Quest &q, std::string &err);
/* what one quest says about others: they exist, none waits for itself, and each quest item is one quest's; false with the
   reason in `err` */
bool check_quest_links(const std::vector<Quest> &quests, std::string &err);
