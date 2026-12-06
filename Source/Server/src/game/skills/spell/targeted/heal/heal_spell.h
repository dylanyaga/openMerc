/*
 * HealSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_HEAL_HEAL_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_HEAL_HEAL_SPELL_H

#include "game/skills/spell/targeted/targeted_spell.h"

/* healing another is changed by race and moon, healing oneself isn't */
class HealSpell final : public TargetedSpell {
  public:
    int cast(Character c, Character target, int power) const override;

  protected:
    int skill() const override
    {
        return SK_HEAL;
    }
    int cost() const override
    {
        return 25;
    }
    int exhaust() const override
    {
        return seconds(2);
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast heal on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast heal on you.\n";
    }
    const char *felt() const override
    {
        return "You have been healed.\n";
    }
    const char *seen() const override
    {
        return "%s was healed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Heal on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Heal";
    }
};

#endif
