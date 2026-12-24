/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Which of the answers an NPC knows (Common/knowledge_data.h) fits what was said to it: the server's NPCs and the editor's
   "try it" ask the same way. */
#pragma once

#include <string>
#include <vector>

#include "Common/knowledge_data.h"

/* what was said, as an NPC reads it */
struct Sentence {
    std::vector<std::string> words; /* small letters, without those that are not read, some read as another */
    bool exclam = false, question = false;
    bool name = false; /* the NPC was called by its name */
};
Sentence read_sentence(const Knowledge &k, const std::string &text, const std::string &npc_name);

/* how well an answer fits: a word that must be said counts 3 and costs 5 when it is missing, one that may be said counts
   2 and costs 1, a mark counts or costs 1, and each word the answer does not know costs 1 */
int answer_score(const KnowledgeAnswer &answer, const Sentence &sentence);

/* who is asked */
struct Knower {
    int topic = KNOWN_BY_ALL; /* its npc_know_area */
    int level = 0;            /* its npc_knowledge */
    int kind = 0;             /* the template it was made from; -1: whichever an answer asks for */
};
/* the answer it gives, nullptr for none: of two that fit alike the one of its own topic, then the one written first */
const KnowledgeAnswer *best_answer(const Knowledge &k, const Knower &who, const Sentence &sentence);
