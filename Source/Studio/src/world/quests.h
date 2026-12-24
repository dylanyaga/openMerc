/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The quests of the content folder (content/quests/): reading them, and what the server would refuse about them. The
   rules themselves are Common/quest_text.h's, the server reads its files with the same ones. */
#ifndef STUDIO_QUESTS_H
#define STUDIO_QUESTS_H

#include <filesystem>
#include <map>
#include <string>
#include "Common/quest_text.h"
#include "world/map_data.h"

/* what quests may speak of, and its names; only while the map lives */
QuestWorld quest_world(const MapData &map);

/* reads the folder's files; false when one can't be read as a quest. One that names what isn't there (any more) is read:
   it is repaired here. */
bool load_quests(const std::filesystem::path &dir, std::map<int, Quest> &quests, std::string &err);

struct QuestProblems {
    std::map<int, std::string> of; /* by quest: what the server refuses about it */
    std::string together;          /* what the others say of each other; "" = nothing */

    bool none() const
    {
        return of.empty() && together.empty();
    }
};
/* one quest by itself; "" = nothing */
std::string quest_problem(const Quest &q, const QuestWorld &world);
QuestProblems quest_problems(const std::map<int, Quest> &quests, const QuestWorld &world);

/* another type for the objective: its line stays, and who and where as far as the new type speaks of them (no items: they
   are ordinary ones for one type and quest items for the other) */
void turn_into(QuestObjective &o, QuestGoal goal);

/* the first free number */
int free_quest_number(const std::map<int, Quest> &quests);

#endif
