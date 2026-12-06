/*
 * ImmunitySkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_PASSIVE_IMMUNITY_IMMUNITY_SKILL_H
#define OPENMERC_SKILLS_SKILL_PASSIVE_IMMUNITY_IMMUNITY_SKILL_H

#include "game/skills/skill/passive/passive_skill.h"

class ImmunitySkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You use this skill automatically when someone casts evil spells on you.\n";
    }
};

#endif
