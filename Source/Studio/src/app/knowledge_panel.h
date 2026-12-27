/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Dialogue workspace: what NPCs answer to what is said to them, the riddles and the notes on the labyrinth's switches
   (content/knowledge/). It has no map: the topics on the left, the chosen one's answers in the middle, what is wrong with
   it, who knows it and a sentence to try on the right. As with quests, any state can be kept, only a save leaves out what
   the server would refuse. */
#ifndef STUDIO_KNOWLEDGE_PANEL_H
#define STUDIO_KNOWLEDGE_PANEL_H

#include <string>
#include <vector>
#include "edit/editor.h"
#include "world/knowledge.h"
#include "world/map_data.h"

struct KnowledgeUi {
    /* what is not a topic has a number too */
    static constexpr int WORDS = -1, RIDDLES = -2, SWITCHES = -3;

    int chosen = KNOWN_BY_ALL; /* a topic's number, or one of these */
    Knowledge form;            /* what is being edited: it follows the map's while nothing is being typed */
    int riddler = 0, row = 0;  /* which of them is shown */
    char find[64] = {};
    char say[200] = {}; /* the sentence to try */
    int asked = 0;      /* the NPC who is asked, 0 = the first who knows the topic */
    /* what is wrong and who knows the chosen topic, worked out again when something changed and now and then */
    KnowledgeProblems problems;
    std::vector<int> knowers; /* numbers */
    Knowledge checked;
    int checked_for = 0;
    double checked_at = -1;
};

/* the topics and the other pages, and making and deleting topics; returns what to say */
std::string knowledge_list(Editor &ed, const MapData &map, KnowledgeUi &ui);
/* the chosen page's form */
void knowledge_editor(Editor &ed, const MapData &map, KnowledgeUi &ui);
/* what is wrong, who knows it, a sentence to try; returns the NPC (index into map.npcs) to be shown on the map, or -1 */
int knowledge_details(const MapData &map, KnowledgeUi &ui);

#endif
