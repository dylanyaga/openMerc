/*
 * ProtectSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_PROTECT_PROTECT_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_PROTECT_PROTECT_SPELL_H

#include "game/skills/spell/targeted/buff/buff_spell.h"

class ProtectSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_PROTECT;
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
        return "%s tried to cast protect on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast protect on you.\n";
    }
    const char *felt() const override
    {
        return "You feel protected.\n";
    }
    const char *seen() const override
    {
        return "%s is now protected.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Protect on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Protect";
    }
    const char *item_name() const override
    {
        return "Protection";
    }
    int sprite() const override
    {
        return 86;
    }
    const char *where() const override
    {
        return "skill_protect";
    }
    void apply(Item it, int power) const override
    {
        it->armor[1] = power / 4 + 4;
    }
};

#endif
