/*
 * MagicShieldSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_MAGIC_SHIELD_MAGIC_SHIELD_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_MAGIC_SHIELD_MAGIC_SHIELD_SPELL_H

#include "game/skills/spell/targeted/buff/buff_spell.h"

/* only on oneself; it lasts by power (race and moon change that) and is as
   strong as it lasts; the target's Sense is held against the caster's power */
class MagicShieldSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_MSHIELD;
    }
    Aim aim() const override
    {
        return Aim::self;
    }
    int cost() const override
    {
        return 25;
    }
    int exhaust() const override
    {
        return seconds(3);
    }
    const char *failed_seen() const override
    {
        return nullptr;
    } /* never: only on oneself */
    const char *cast_on_you() const override
    {
        return "%s cast magic shield on you.\n";
    }
    const char *felt() const override
    {
        return "Magic Shield active!\n";
    }
    const char *seen() const override
    {
        return "%s's Magic Shield activated.\n";
    }
    const char *chlog_on() const override
    {
        return "Cast Magic Shield on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Magic Shield";
    }
    const char *item_name() const override
    {
        return "Magic Shield";
    }
    int sprite() const override
    {
        return 95;
    }
    const char *where() const override
    {
        return "skill_mshield";
    }
    bool capped() const override
    {
        return false;
    }
    void apply(Item it, int power) const override
    {
        it->armor[1] = it->active / 1024 + 1;
    }
    int fill(Item it, Character c, int power) const override;
};

#endif
