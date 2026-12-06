/*
 * LockSkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_PASSIVE_LOCK_LOCK_SKILL_H
#define OPENMERC_SKILLS_SKILL_PASSIVE_LOCK_LOCK_SKILL_H

#include "game/skills/skill/passive/passive_skill.h"

/* the passive skills, by when they work */
class LockSkill final : public PassiveSkill {
  public:
    const char *note() const override
    {
        return "You cannot use this skill directly. Hold a lock-pick under your mouse cursor and click on the door.\n";
    }
};

#endif
