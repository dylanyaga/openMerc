/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the NPCs know: what they answer when a player says something near them, the riddles of the labyrinth's riddlers
   and what the notes on its switches say. Content: the files of content/knowledge/ (Common/knowledge_text.h). */
#pragma once

#include <iterator>
#include <string>
#include <vector>

/* The words of an answer. The first character says what the rest is:
     "!stone"  must be said        "?old"  may be said
     "?" a question mark, "!" an exclamation mark, "$" the NPC's name: each may be there */
constexpr int KNOWLEDGE_WORDS = 20;        /* the most words an answer has, and the most of a sentence that are read */
constexpr int KNOWLEDGE_WORD_LETTERS = 39; /* the longest word */
constexpr int KNOWLEDGE_TEXT = 300;        /* what an NPC can say at once */

/* an answer that is more than a text: the server's code does it (game/npc/conversation.cpp) */
struct KnowledgeDeed {
    const char *name;
    const char *what; /* for the editor */
};
inline constexpr KnowledgeDeed KNOWLEDGE_DEEDS[] = {
        {"health", "says how it feels"},
        {"shop", "says how to trade, if it is a merchant"},
        {"greet", "says its greeting"},
        {"whoami", "says who it is"},
        {"where", "says where it is"},
        {"time", "says the date and the time"},
        {"points", "says the text with the Cityguard's points and what one is worth"},
        {"stop", "a companion stops"},
        {"move", "a companion moves"},
        {"attack", "a companion attacks"},
        {"wait", "a companion waits"},
        {"follow", "a companion follows"},
        {"transfer", "a companion gives its experience to its master"},
        {"spells", "a companion lists the spells on it"},
        {"quiet", "a companion is quiet, or talks again"},
};

inline bool is_knowledge_deed(const std::string &name)
{
    for (const KnowledgeDeed &d : KNOWLEDGE_DEEDS) {
        if (name == d.name) {
            return true;
        }
    }
    return false;
}

struct KnowledgeAnswer {
    std::vector<std::string> words;
    std::string text; /* %s is the speaker's name; may be empty when there is a deed */
    int level = 0;    /* the npc_knowledge an NPC needs */
    int npc = 0;      /* only NPCs of this template know it; 0: any */
    std::string deed; /* one of KNOWLEDGE_DEEDS; "": it says the text */

    bool operator==(const KnowledgeAnswer &) const = default;
};

/* what the NPCs with this number as their npc_know_area know; KNOWN_BY_ALL: every NPC */
constexpr int KNOWN_BY_ALL = 0;
constexpr int KNOWS_EVERYTHING = 12345; /* an NPC with this npc_know_area knows every topic */

struct KnowledgeTopic {
    int number = 0;
    std::string name; /* for people: what it is about */
    std::vector<KnowledgeAnswer> answers;

    bool operator==(const KnowledgeTopic &) const = default;
};

/* words that are read as one: "enemies" as "danger" */
struct SameWords {
    std::string meaning;
    std::vector<std::string> words;

    bool operator==(const SameWords &) const = default;
};

struct Riddle {
    std::vector<std::string> lines;
    std::vector<std::string> solutions; /* words: any of them is right */

    bool operator==(const Riddle &) const = default;
};

/* the labyrinth's riddlers are NPCs whose npc_know_area is one of these numbers */
constexpr int RIDDLER_FIRST = 21, RIDDLER_COUNT = 5;

struct Riddler {
    int x = 0, y = 0; /* where who solves the riddle is brought */
    std::vector<Riddle> riddles;

    bool operator==(const Riddler &) const = default;
};

/* the labyrinth's rows of switches: each switch has a note with a statement, and is to be on when it is true */
constexpr int SWITCH_ROWS = 5, SWITCHES_IN_ROW = 6;

constexpr int SWITCH_NOTE_TEXT = 120; /* the longest: the switch's description has room for no more */

struct SwitchNote {
    std::string text;
    bool is_true = false;

    bool operator==(const SwitchNote &) const = default;
};

struct Knowledge {
    std::vector<KnowledgeTopic> topics; /* by number */
    std::vector<std::string> ignored;   /* words that are not read at all */
    std::vector<SameWords> same;
    Riddler riddlers[RIDDLER_COUNT];
    std::vector<SwitchNote> notes[SWITCH_ROWS];

    const KnowledgeTopic *topic(int number) const
    {
        for (const KnowledgeTopic &t : topics) {
            if (t.number == number) {
                return &t;
            }
        }
        return nullptr;
    }
    bool operator==(const Knowledge &) const = default;
};
