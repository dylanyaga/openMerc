/*
 * IdentifySpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_IDENTIFY_IDENTIFY_SPELL_H
#define OPENMERC_SKILLS_SPELL_IDENTIFY_IDENTIFY_SPELL_H

#include "game/skills/spell/spell.h"

class IdentifySpell final : public Spell {
  public:
    void use(Character c) const override;
    int cost() const override
    {
        return 25;
    }
};

#endif
