/*
 * FightingSkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_PASSIVE_FIGHTING_FIGHTING_SKILL_H
#define OPENMERC_SKILLS_SKILL_PASSIVE_FIGHTING_FIGHTING_SKILL_H

#include "game/skills/skill/passive/passive_skill.h"

/* the weapon skills and Surround Hit */
class FightingSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when you fight.\n";
    }
};

#endif
