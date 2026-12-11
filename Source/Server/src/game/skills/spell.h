/*
 * Spell (game/skills/ability.h): the magic abilities.
 */
#ifndef OPENMERC_SKILLS_SPELL_H
#define OPENMERC_SKILLS_SPELL_H

#include "core/entity.h"
#include "game/skills/ability.h"

class Spell : public Ability {
  public:
    bool magic() const final
    {
        return true;
    }
    /* the spell's effect on target with this power, without the costs and
       chances of using it (also for scrolls); 1 = it took. The default:
       the spell has no separate effect (returns 0). */
    virtual int cast(Character caster, Character target, int power) const;
    /* the mana a cast pays; the default: no fixed cost (9999) */
    virtual int cost() const
    {
        return 9999;
    }
    /* the mana an NPC expects it to cost when choosing a spell (try_spell,
       can_spell, help_friend's budget); the default: cost() */
    virtual int npc_cost(Character caster) const;
};

#endif
