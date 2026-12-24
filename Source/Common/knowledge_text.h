/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The files of content/knowledge/ (Common/knowledge_data.h): their text and their reading, as dump-content and
   load-content (and Studio) do it.
     NNNN-name.toml   what the NPCs of one npc_know_area answer (0000: every NPC)
     words.toml       the words that are not read, and those that are read as another
     riddles.toml     the riddlers' riddles
     switches.toml    the notes on the labyrinth's switches */
#pragma once

#include <functional>
#include <map>
#include <string>

#include "Common/knowledge_data.h"
#include "Common/toml.h"

struct KnowledgeNames {
    std::function<bool(int)> npc;             /* is there a character template of this number (none: any will do) */
    std::function<std::string(int)> npc_name; /* for the comments (none: no comments) */
};

/* every file's text, by its name without ".toml" */
std::map<std::string, std::string> knowledge_files(const Knowledge &k, const KnowledgeNames &names);
std::string knowledge_topic_toml(const KnowledgeTopic &topic, const KnowledgeNames &names);
/* "0004-aston" */
std::string knowledge_topic_file(const KnowledgeTopic &topic);

/* adds what one file says to `k`; false with the reason in `err` */
bool read_knowledge_file(const std::string &name, const TomlTable &t, const KnowledgeNames &names, Knowledge &k,
                         std::string &err);
/* what only all files together show: no topic twice, every word of an answer can be heard, enough notes for a row of
   switches; sorts the topics by number. False with the reason in `err` */
bool finish_knowledge(Knowledge &k, std::string &err);

/* what is wrong with one answer; "" for nothing */
std::string wrong_answer(const KnowledgeAnswer &a);
/* why a word of an answer ("!foe") is never heard, though somebody says it; "" when it is */
std::string never_heard(const Knowledge &k, const std::string &word);

/* "!where ?old !castle ?" to the words and back, as a person writes them */
std::vector<std::string> split_words(const std::string &text);
std::string join_words(const std::vector<std::string> &words);
