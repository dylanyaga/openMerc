/*
 * RecallSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_RECALL_RECALL_SPELL_H
#define OPENMERC_SKILLS_SPELL_RECALL_RECALL_SPELL_H

#include "game/skills/spell/spell.h"

class RecallSpell final : public Spell {
  public:
    void use(Character c) const override;
    int cost() const override
    {
        return 15;
    }
};

#endif
