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
 * A character's values that experience raises (stat.cpp): hitpoints,
 * endurance, mana, an attribute, a skill. Stat::raise() and lower() go the
 * same way for all; each Stat value says where it is kept and what raising
 * it costs. Used by Character::raise_*() / lower_*() (stats.cpp)
 * and the pool scrolls (item_magic.cpp).
 */
#ifndef OPENMERC_STAT_H
#define OPENMERC_STAT_H

class Character;
struct character;

struct Stat {
    /* the value's part (ST_*) and setting its bare value; index: which
       attribute or skill */
    int (*get)(Character c, int index, int part);
    void (*set)(Character c, int index, int v);
    /* what raising it from v costs (RaiseCost) */
    int (*cost)(int v, int difficulty);
    int index = 0;

    /* the bare value, its maximum and difficulty, and setting the bare value */
    int bare(Character c) const;
    int maximum(Character c) const;
    int difficulty(Character c) const;
    void set_bare(Character c, int v) const;
    /* +1, paid from c's unspent points; false: at 0, at its maximum or
       too dear */
    bool raise(Character c) const;
    /* -1 (not below 10), its cost taken from c's experience total */
    bool lower(Character c) const;
};

extern const Stat hp_stat, end_stat, mana_stat;
/* attribute a (AT_*) */
Stat attrib_stat(int a);
/* skill sk (SK_*) */
Stat skill_stat(int sk);

/* what a creature with these values is worth: its points_tot (Common/creature_experience.h) */
int experience_worth(const character &c);
/* the same for an NPC that is placed: what helps it notice others and hide adds nothing */
int placed_npc_worth(character c);

#endif
