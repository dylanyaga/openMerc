/*
 * EnhanceSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_ENHANCE_ENHANCE_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_ENHANCE_ENHANCE_SPELL_H

#include "game/skills/spell/targeted/buff/buff_spell.h"

class EnhanceSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_ENHANCE;
    }
    int cost() const override
    {
        return 15;
    }
    int exhaust() const override
    {
        return TICKS / 2;
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast enhance weapon on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast enhance weapon on you.\n";
    }
    const char *felt() const override
    {
        return "Your weapon feels stronger.\n";
    }
    const char *seen() const override
    {
        return "%s's weapon is now stronger.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Enhance on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Enhance";
    }
    const char *item_name() const override
    {
        return "Enhance Weapon";
    }
    int sprite() const override
    {
        return 87;
    }
    const char *where() const override
    {
        return "skill_enhance";
    }
    void apply(Item it, int power) const override
    {
        it->weapon[1] = power / 4 + 4;
    }
};

#endif
