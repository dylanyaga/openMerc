/*
 * Skill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_SKILL_H
#define OPENMERC_SKILLS_SKILL_SKILL_H

#include "game/skills/ability.h"

class Skill : public Ability {
  public:
    bool magic() const final
    {
        return false;
    }
};

#endif
