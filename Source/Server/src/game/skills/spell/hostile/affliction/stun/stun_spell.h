/*
 * StunSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_STUN_STUN_SPELL_H
#define OPENMERC_SKILLS_SPELL_HOSTILE_AFFLICTION_STUN_STUN_SPELL_H

#include "game/skills/spell/hostile/affliction/affliction_spell.h"

class StunSpell final : public AfflictionSpell {
  protected:
    int skill() const override
    {
        return SK_STUN;
    }
    int cost() const override
    {
        return 20;
    }
    int d20() const override
    {
        return 12;
    }
    int exhaust() const override
    {
        return seconds(3);
    }
    bool pay_before_may_attack() const override
    {
        return false;
    }
    bool tell_before_adding() const override
    {
        return true;
    }
    const char *item_name() const override
    {
        return "Stun";
    }
    int sprite() const override
    {
        return 91;
    }
    const char *where() const override
    {
        return "skill_stun";
    }
    void apply(Item it, int power) const override
    {
        it->duration = it->active = power + TICKS;
    }
    const char *not_self() const override
    {
        return "You cannot stun yourself!\n";
    }
    const char *failed_seen() const override
    {
        return "%s tried to cast stun on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast stun on you.\n";
    }
    const char *felt() const override
    {
        return "You have been stunned.\n";
    }
    const char *seen() const override
    {
        return "%s was stunned.\n";
    }
    bool seen_by_reference() const override
    {
        return true;
    }
    const char *chlog_on() const override
    {
        return "Cast Stun on %s";
    }
};

#endif
