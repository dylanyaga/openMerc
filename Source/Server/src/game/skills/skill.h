/*
 * Skill (game/skills/ability.h): the abilities that aren't magic.
 */
#ifndef OPENMERC_SKILLS_SKILL_H
#define OPENMERC_SKILLS_SKILL_H

#include "core/entity.h"
#include "game/skills/ability.h"

class Skill : public Ability {
  public:
    bool magic() const final
    {
        return false;
    }
};

/* a skill that works by itself: using it tells the player its note */
class PassiveSkill final : public Skill {
  public:
    constexpr explicit PassiveSkill(const char *note) : note_(note)
    {}
    void use(Character c) const override;
    /* what using it tells the player */
    const char *note() const
    {
        return note_;
    }

  private:
    const char *note_;
};

#endif
