/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the NPCs know (content/knowledge/): reading the files, and what the server would refuse about them. The rules
   themselves are Common/knowledge_text.h's, the server reads its files with the same ones. */
#ifndef STUDIO_KNOWLEDGE_H
#define STUDIO_KNOWLEDGE_H

#include <filesystem>
#include <map>
#include <string>
#include "Common/knowledge_text.h"
#include "world/map_data.h"

/* which kinds an answer may be for, and their names; only while the map lives */
KnowledgeNames knowledge_names(const MapData &map);

/* reads the folder's files; false when one can't be read. One that names a kind that isn't there (any more) is read: it is
   repaired here. */
bool load_knowledge(const std::filesystem::path &dir, Knowledge &k, std::string &err);

/* by file ("0004-aston", "words" ...): what the server refuses about it */
using KnowledgeProblems = std::map<std::string, std::string>;
KnowledgeProblems knowledge_problems(const Knowledge &k, const KnowledgeNames &names);

/* what of it can be saved: a file the server would refuse stays as it `was`; `held` says which and why ("" = none) */
Knowledge fit_knowledge(const Knowledge &k, const Knowledge &was, const KnowledgeNames &names, std::string &held);

/* the words of an answer that must be said, and those that may be with the marks ("old ? $"); and both back */
std::string needed_words(const KnowledgeAnswer &a);
std::string other_words(const KnowledgeAnswer &a);
void set_words(KnowledgeAnswer &a, const std::string &needed, const std::string &others);

/* the first free number of a topic an ordinary NPC can know (not the riddlers') */
int free_topic_number(const Knowledge &k);

#endif
