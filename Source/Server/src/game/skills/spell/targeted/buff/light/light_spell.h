/*
 * LightSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_BUFF_LIGHT_LIGHT_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_BUFF_LIGHT_LIGHT_SPELL_H

#include "game/skills/spell/targeted/buff/buff_spell.h"

/* a player casting it counts as talking (the flood check) */
class LightSpell final : public BuffSpell {
  protected:
    int skill() const override
    {
        return SK_LIGHT;
    }
    Aim aim() const override
    {
        return Aim::any;
    }
    int cost() const override
    {
        return 5;
    }
    int exhaust() const override
    {
        return TICKS / 4;
    }
    bool opening(Character c) const override;
    const char *failed_seen() const override
    {
        return "%s tried to cast light on you but failed.\n";
    }
    const char *cast_on_you() const override
    {
        return "%s cast light on you.\n";
    }
    const char *felt() const override
    {
        return "You start to emit light.\n";
    }
    int felt_level() const override
    {
        return 1;
    }
    const char *seen() const override
    {
        return "%s starts to emit light.\n";
    }
    bool seen_by_area() const override
    {
        return true;
    }
    const char *chlog_on() const override
    {
        return "Cast Light on %s";
    }
    const char *chlog_self() const override
    {
        return "Cast Light";
    }
    const char *item_name() const override
    {
        return "Light";
    }
    int sprite() const override
    {
        return 85;
    }
    const char *where() const override
    {
        return "skill_light";
    }
    bool capped() const override
    {
        return false;
    }
    int duration() const override
    {
        return minutes(30);
    }
    void apply(Item it, int power) const override
    {
        it->light[1] = min(250, power * 4);
    }
};

#endif
