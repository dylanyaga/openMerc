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
 * Lab 9: five riddlers (NPCs with an area of knowledge of their own, from
 * RIDDLER_FIRST on) each ask one player at a time a riddle, and five banks
 * of true/false switches open one-way doors. Riddles holds what changes:
 * whom each riddler is asking, which riddle, the attempts and time left,
 * and the questions each bank shows (game().riddles). The texts are
 * content (game().knowledge, Common/knowledge_data.h); where the switches
 * stand is in lab9.cpp.
 */
#ifndef OPENMERC_LAB9_H
#define OPENMERC_LAB9_H

#include "Common/knowledge_data.h"

class Character; /* core/entity.h */

// How long before the time for the riddle is up (3 minutes)
#define RIDDLE_TIMEOUT (3 * 60 * TICKS)

// how many attempts a player has to solve.
#define RIDDLE_ATTEMPTS 3

/* whether an NPC is one of the riddlers */
bool is_riddler(Character npc);

class Riddles {
  public:
    /* the riddlers */

    /* a player says something: the answer to the riddle they were asked?
       (Character::say()). True when it was right (the player is sent on). */
    bool hear(Character speaker, const char *text);
    /* the riddler asks the player a riddle chosen at random */
    void pose(Character riddler, Character guesser);
    /* whom a riddler is asking (none: 0); riddler must be one */
    Character guesser(Character riddler) const;
    /* every tick of a riddler (the generic NPC brain's high()): when the time is up, the
       riddler forgets the guesser; does nothing for other characters */
    void count_down(Character riddler);
    /* there are other riddles now: whoever is at one has to begin again */
    void forget_guessers(void);

    /* the switch banks (numbered 1 to SWITCH_ROWS) */

    /* start-up: new questions for every bank, doors closed */
    void init(void);
    /* switches off, new questions; and the door closed if close_door */
    void reset_bank(int bankno, bool close_door);
    /* opens the bank's door if every switch is right, closes it if not;
       true if open */
    bool check_door(int bankno);

  private:
    /* per riddler (area - RIDDLER_FIRST) */
    int guesser_[RIDDLER_COUNT] = {};   /* whom it is asking (cn), 0 = nobody */
    int riddle_no_[RIDDLER_COUNT] = {}; /* from 1 */
    int timeout_[RIDDLER_COUNT] = {};   /* ticks left */
    int attempts_[RIDDLER_COUNT] = {};  /* answers left */

    /* the BANK_QUESTIONS numbers (1-based) each bank's switches show */
    int questions_[SWITCH_ROWS][SWITCHES_IN_ROW] = {};
};

#endif
