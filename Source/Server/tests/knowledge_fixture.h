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
 * What the NPCs of a test know: a few answers of every sort, riddles and
 * switch notes (game().knowledge), so that no test needs content/knowledge.
 */
#ifndef OPENMERC_TESTS_KNOWLEDGE_FIXTURE_H
#define OPENMERC_TESTS_KNOWLEDGE_FIXTURE_H

#include <string>

#include "Common/knowledge_data.h"
#include "app/game.h"
#include "core/numbers.h"

constexpr int TOPIC_CITY = 4, TOPIC_MINE = 15, TOPIC_STRONGHOLD = 16; /* npc_know_area */
constexpr int KNOWING_TEMPLATE = 90;                                  /* the one kind that knows about the potion */

inline Knowledge a_little_knowledge()
{
    Knowledge k;

    k.ignored = {"the", "a", "an", "of", "is", "that", "oh"};
    k.same = {{"danger", {"dangers", "enemies"}},
              {"where", {"wheres"}},
              {"hello", {"hi", "hail"}},
              {"bye", {"goodbye"}},
              {"what", {"whats"}}};
    k.topics = {
            {KNOWN_BY_ALL,
             "Everyone",
             {{{"!how", "!are", "!you", "?"}, "", 0, 0, "health"},
              {{"!who", "!are", "!you", "?"}, "", 0, 0, "whoami"},
              {{"!where", "!are", "!you", "?"}, "", 0, 0, "where"},
              {{"!where", "!am", "!i", "?"}, "", 0, 0, "where"},
              {{"!buy"}, "", 0, 0, "shop"},
              {{"!sell"}, "", 0, 0, "shop"},
              {{"!shop"}, "", 0, 0, "shop"},
              {{"!hello", "!", "$"}, "", 0, 0, "greet"},
              {{"!time", "!what", "?"}, "", 0, 0, "time"},
              {{"!bye", "!", "$"}, "Goodbye, %s."},
              {{"!who", "!skua", "?"}, "Skua is the god of justice and order."},
              {{"!stop"}, "", 0, CT_COMPANION, "stop"},
              {{"!move"}, "", 0, CT_COMPANION, "move"},
              {{"!attack"}, "", 0, CT_COMPANION, "attack"},
              {{"!wait"}, "", 0, CT_COMPANION, "wait"},
              {{"!follow"}, "", 0, CT_COMPANION, "follow"},
              {{"!transfer"}, "", 0, CT_COMPANION, "transfer"},
              {{"!geronimo"}, "", 0, CT_COMPANION, "spells"},
              {{"!quiet"}, "", 0, CT_COMPANION, "quiet"}}},
            {TOPIC_CITY,
             "City",
             {{{"!where", "!tavern", "?"}, "The tavern lies in the north part of the city."},
              {{"!where", "?haunted", "!castle", "?"}, "The Haunted Castle is in the south-east corner of the city."},
              {{"!danger", "?haunted", "!castle", "?"}, "There are ghosts in it, %s.", 25},
              {{"!why", "?want", "!potion", "?"}, "It would cure me.", 0, KNOWING_TEMPLATE}}},
            {TOPIC_MINE, "Mine", {{{"!where", "!mine", "?"}, "The mine is north of the temple.", 10}}},
            {TOPIC_STRONGHOLD,
             "Stronghold",
             {{{"!points", "?"},
               "You have %s points. At your level, a point is worth %s experience to you.",
               0,
               CT_CANDLEGUARD,
               "points"}}}};

    for (int n = 0; n < RIDDLER_COUNT; n++) {
        const std::string which = std::to_string(n + 1);

        k.riddlers[n] = {ARENA_X + 30 + n,
                         ARENA_Y + 20,
                         {{{"It fears the sun.", "What is it?"}, {"ice"}},
                          {{"It calls back.", "What is it?"}, {"echo", "voice"}},
                          {{"It has the number " + which + ".", "Who asks?"}, {"riddler" + which}}}};
    }
    for (int row = 0; row < SWITCH_ROWS; row++) {
        for (int n = 0; n < SWITCHES_IN_ROW + 2; n++) {
            k.notes[row].push_back(
                    {"Note " + std::to_string(n) + " of row " + std::to_string(row + 1) + ".", (n + row) % 3 != 0});
        }
    }
    return k;
}

#endif
