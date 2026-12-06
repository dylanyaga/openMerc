/*
 * RepairSkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_REPAIR_REPAIR_SKILL_H
#define OPENMERC_SKILLS_SKILL_REPAIR_REPAIR_SKILL_H

#include "game/skills/skill/skill.h"

class RepairSkill final : public Skill {
  public:
    void use(Character c) const override;
};

#endif
