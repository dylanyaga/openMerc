/*
 * HostileSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_HOSTILE_HOSTILE_SPELL_H
#define OPENMERC_SKILLS_SPELL_HOSTILE_HOSTILE_SPELL_H

#include "core/entity.h"
#include "app/game_log.h"
#include "game/skills/spell/spell.h"

/* a spell against an enemy: the shared steps */
class HostileSpell : public Spell {
  protected:
    /* the skill: its level is the power */
    virtual int skill() const = 0;
    /* to a caster aiming at himself */
    virtual const char *not_self() const = 0;
    /* to a target who senses a failed cast ("%s": the caster's reference) */
    virtual const char *failed_seen() const = 0;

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

template <class Fn> void HostileSpell::side_attackers(Character c, Character target, Fn fn)
{
    for (int off : {1, -1, MAPX, -MAPX}) {
        Character co = Tile(c.pos() + off).character();
        if (co && co->attack_cn == c.nr() && target != co) {
            fn(co);
        }
    }
}

#endif
