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
 * A spell against an enemy: the parts a hostile spell has (Hostile) and the
 * steps they share.
 */
#ifndef OPENMERC_SKILLS_HOSTILE_H
#define OPENMERC_SKILLS_HOSTILE_H

#include "core/entity.h"
#include "app/game_log.h"

struct Hostile {
    /* the skill: its level is the power */
    int skill;
    /* to a caster aiming at himself */
    const char *not_self;
    /* to a target who senses a failed cast ("%s": the caster's reference) */
    const char *failed_seen;

    /* the chosen target, else whom c attacks, else c */
    static Character target_of(Character c);
    /* true (and c is told) if c aims at himself */
    bool at_self(Character c, Character target) const;
    /* false (and c is told) if c can't see target */
    static bool in_sight(Character c, Character target);
    /* false (and the log says so) if c may not attack target */
    static bool may_attack(Character c, Character target);
    /* a failed cast at this skill level: a target who senses it is told and
       turns on c */
    void tell_failed(Character c, Character target, int level) const;
    /* fn(co) for each one next to c who attacks c, other than target */
    template <class Fn> static void side_attackers(Character c, Character target, Fn fn);
};

template <class Fn> void Hostile::side_attackers(Character c, Character target, Fn fn)
{
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            fn(co);
        }
    }
}

#endif
