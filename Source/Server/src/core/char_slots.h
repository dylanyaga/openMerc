/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sizes of a character's lists and the numbers say_text(n) takes. */
#ifndef OPENMERC_CHAR_SLOTS_H
#define OPENMERC_CHAR_SLOTS_H

/* the numbers say_text(n) takes */
enum {
    SAY_KILL = 0,
    SAY_ENEMY = 1,
    SAY_GREETING = 2,
    SAY_DEATH = 3,
    SAY_GUARD_SHOUT = 4,
    SAY_RESCUE = 5,
    SAY_WARNING = 8,
};

/* how many each list holds */
enum {
    GROUP_MEMBERS = 9,
    IGNORED = 10,
    EXPLORED = 4,
    HARD_IGNORED = 10,
    KILL_FLAGS = 4,
    ENEMIES = 12,
    LOGIN_NETS = 10,
    PATROL_STOPS = 9,
    DOORS_TO_CLOSE = 4,
    LIGHTS_TO_KEEP = 4,
    TALKED_TO = 4,
    ATTACK_GROUPS = 4,
    SALE = 10,
};

#endif
