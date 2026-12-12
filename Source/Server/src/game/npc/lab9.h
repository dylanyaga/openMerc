/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* lab9.h -- definitions and data for lab 9 quest */

/*
 * Lab 9: five riddlers (NPCs with an area of knowledge from RIDDLE_MIN_AREA
 * to RIDDLE_MAX_AREA, one riddler per area) each ask one player at a time a
 * riddle, and five banks of true/false switches open one-way doors.
 * Riddles holds what changes: whom each riddler is asking, which riddle,
 * the attempts and time left, and the questions each bank shows. The fixed
 * texts and places are in lab9.cpp. One Riddles belongs to the Game
 * (game().riddles).
 */
#ifndef OPENMERC_LAB9_H
#define OPENMERC_LAB9_H

class Character; /* core/entity.h */

// How many NPCs are giving out riddles in Lab 9
#define RIDDLEGIVERS 5

// How many riddles each riddle giver knows
#define MAX_RIDDLES 11

// How long before the time for the riddle is up (3 minutes)
#define RIDDLE_TIMEOUT (3 * 60 * TICKS)

// Areas of knowledge define a riddlegiver
#define RIDDLE_MIN_AREA 21
#define RIDDLE_MAX_AREA 25

// how many attempts a player has to solve.
#define RIDDLE_ATTEMPTS 3

// Number of true-false switch banks
#define BANKS 5
// Number of switches per bank
#define SWITCHES 6
// Number of questions available (PER_BLOCK chosen at random)
#define BANK_QUESTIONS 8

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

    /* the switch banks (numbered 1 to BANKS) */

    /* start-up: new questions for every bank, doors closed */
    void init(void);
    /* switches off, new questions; and the door closed if close_door */
    void reset_bank(int bankno, bool close_door);
    /* opens the bank's door if every switch is right, closes it if not;
       true if open */
    bool check_door(int bankno);

  private:
    /* per riddler (area - RIDDLE_MIN_AREA) */
    int guesser_[RIDDLEGIVERS] = {};   /* whom it is asking (cn), 0 = nobody */
    int riddle_no_[RIDDLEGIVERS] = {}; /* 1..MAX_RIDDLES */
    int timeout_[RIDDLEGIVERS] = {};   /* ticks left */
    int attempts_[RIDDLEGIVERS] = {};  /* answers left */

    /* the BANK_QUESTIONS numbers (1-based) each bank's switches show */
    int questions_[BANKS][SWITCHES] = {};
};

#endif
