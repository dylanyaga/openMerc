/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Quests workspace: what NPCs ask of players and give for it (content/quests/). It has no map: the quests on the
   left, the chosen one's form in the middle, what is wrong with it on the right. Any state can be kept, only a save
   leaves out a quest the server would refuse. */
#ifndef STUDIO_QUEST_PANEL_H
#define STUDIO_QUEST_PANEL_H

#include <map>
#include <string>
#include "edit/editor.h"
#include "world/map_data.h"
#include "world/quests.h"

struct QuestUi {
    int chosen = 0; /* the quest's number, 0 = none */
    Quest form;     /* what is being edited: it follows the map's quest while nothing is being typed */
    char find[64] = {};
    int like = 0; /* the item a new quest item is to look like */
    /* what is wrong, worked out again when a quest changed and now and then (what they speak of may have gone) */
    QuestProblems problems;
    std::map<int, Quest> checked;
    double checked_at = -1;
};

/* the quests, and making and deleting them; returns what to say */
std::string quest_list(Editor &ed, const MapData &map, QuestUi &ui);
/* the chosen quest's form; returns what to say */
std::string quest_editor(Editor &ed, const MapData &map, QuestUi &ui);
/* what is wrong with it, and who has to do with it; returns the NPC (index into map.npcs) to be shown on the map, or -1 */
int quest_details(const MapData &map, QuestUi &ui);

#endif
