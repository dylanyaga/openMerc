/*
 * BlessSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_BLESS_BLESS_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_BLESS_BLESS_SPELL_H

#include "game/skills/spell/targeted/buff/buff_spell.h"

class BlessSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_BLESS;
    }
    int cost() const override
    {
        return 35;
    }
    int exhaust() const override
    {
        return TICKS;
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast bless on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast bless on you.\n";
    }
    const char *felt() const override
    {
        return "You have been blessed.\n";
    }
    const char *seen() const override
    {
        return "%s was blessed.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Bless on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Bless";
    }
    const char *item_name() const override
    {
        return "Bless";
    }
    int sprite() const override
    {
        return 88;
    }
    const char *where() const override
    {
        return "skill_bless";
    }
    void apply(Item it, int power) const override;
};

#endif
