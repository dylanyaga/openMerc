/*
 * CurseSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_CURSE_CURSE_SPELL_H
#define OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_CURSE_CURSE_SPELL_H

#include "game/skills/spell/hostile/affliction/affliction_spell.h"

class CurseSpell final : public AfflictionSpell {
  protected:
    int skill() const override
    {
        return SK_CURSE;
    }
    int cost() const override
    {
        return 35;
    }
    int d20() const override
    {
        return 10;
    }
    int exhaust() const override
    {
        return seconds(4);
    }
    bool pay_before_may_attack() const override
    {
        return true;
    }
    bool tell_before_adding() const override
    {
        return false;
    }
    const char *item_name() const override
    {
        return "Curse";
    }
    int sprite() const override
    {
        return 89;
    }
    const char *where() const override
    {
        return "spell_curse";
    }
    void apply(Item it, int power) const override;
    const char *not_self() const override
    {
        return "You cannot curse yourself!\n";
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast curse on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast curse on you.\n";
    }
    const char *felt() const override
    {
        return "You have been cursed.\n";
    }
    const char *seen() const override
    {
        return "%s was cursed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Curse on %s";
    }
};

#endif
