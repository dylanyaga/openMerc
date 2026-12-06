/*
 * WarcrySkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_WARCRY_WARCRY_SKILL_H
#define OPENMERC_SKILLS_SKILL_WARCRY_WARCRY_SKILL_H

#include "game/skills/skill/skill.h"

class WarcrySkill final : public Skill {
  public:
    void use(Character c) const override;

  private:
    /* the warcry on target: 1 = it was frightened */
    int frighten(Character c, Character target, int power) const;
};

#endif
