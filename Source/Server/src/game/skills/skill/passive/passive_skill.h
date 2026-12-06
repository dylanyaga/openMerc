/*
 * PassiveSkill (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SKILL_PASSIVE_PASSIVE_SKILL_H
#define OPENMERC_SKILLS_SKILL_PASSIVE_PASSIVE_SKILL_H

#include "game/skills/skill/skill.h"

class PassiveSkill : public Skill {
  public:
    void use(Character c) const final; /* tells c the note */
    /* what using it tells the player */
    virtual const char *note() const = 0;
};

#endif
