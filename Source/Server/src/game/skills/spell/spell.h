/*
 * Spell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_SPELL_H
#define OPENMERC_SKILLS_SPELL_SPELL_H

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
};

#endif
