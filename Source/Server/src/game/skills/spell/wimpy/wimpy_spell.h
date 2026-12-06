/*
 * WimpySpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_WIMPY_WIMPY_SPELL_H
#define OPENMERC_SKILLS_SPELL_WIMPY_WIMPY_SPELL_H

#include "game/skills/spell/spell.h"

class WimpySpell final : public Spell {
  public:
    void use(Character c) const override;
};

#endif
