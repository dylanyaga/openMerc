/*
 * StillSkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_PASSIVE_STILL_STILL_SKILL_H
#define OPENMERC_SKILLS_SKILL_PASSIVE_STILL_STILL_SKILL_H

#include "game/skills/skill/passive/passive_skill.h"

/* Regenerate, Rest, Meditate */
class StillSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when you stand still.\n";
    }
};

#endif
