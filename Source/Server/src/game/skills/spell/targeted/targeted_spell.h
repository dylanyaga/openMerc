/*
 * TargetedSpell (game/skills/ability.h).
 */
#ifndef OPENMERC_SKILLS_SPELL_TARGETED_TARGETED_SPELL_H
#define OPENMERC_SKILLS_SPELL_TARGETED_TARGETED_SPELL_H

#include "core/entity.h"
#include "app/game_log.h"
#include "game/skills/spell/spell.h"

/* whom a targeted spell goes to */
enum class Aim {
    self,     /* the caster */
    any,      /* the chosen target (skill_target1), else the caster */
    friendly, /* the same, but the caster instead of anyone not a player or
                 the caster's own ghost companion (player_or_ghost) */
};

/* a good spell on oneself or a chosen target: use() goes the same way for
   all (opening, target, sight, exhaustion, mana, focus, cast, exhaustion),
   cast() tells the target, the caster and the log with tell_good() */
class TargetedSpell : public Spell {
  public:
    void use(Character c) const final;

  protected:
    /* the skill: its level is the power */
    virtual int skill() const = 0;
    virtual Aim aim() const
    {
        return Aim::friendly;
    }
    /* mana */
    virtual int cost() const = 0;
    /* ticks of exhaustion after it */
    virtual int exhaust() const = 0;
    /* before anything else; false: c doesn't cast (it says why, if at all) */
    virtual bool opening(Character c) const
    {
        return true;
    }

    /* the texts; "%s" is the caster's reference in failed_seen and
       cast_on_you, the target's name in seen and chlog_on */
    /* to a target who senses a failed cast */
    virtual const char *failed_seen() const = 0;
    /* to a target who senses the caster */
    virtual const char *cast_on_you() const = 0;
    /* to a target who doesn't, and to a caster on himself */
    virtual const char *felt() const = 0;
    /* the log level of felt for another target */
    virtual int felt_level() const
    {
        return 0;
    }
    /* to the caster (or the area) about another target */
    virtual const char *seen() const = 0;
    /* seen goes to everyone around the target, not the caster */
    virtual bool seen_by_area() const
    {
        return false;
    }
    /* the caster's chlog line casting on another, and on himself (players only) */
    virtual const char *chlog_on() const = 0;
    virtual const char *chlog_self() const = 0;

    /* the spell on target: give(who) puts it on (false: it didn't take),
       then the target, the caster and the log are told; 1 = it took */
    template <class Give> int tell_good(Character c, Character target, int power, Give give) const;
};

template <class Give> int TargetedSpell::tell_good(Character c, Character target, int power, Give give) const
{
    if (c != target) {
        if (!give(target)) {
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, cast_on_you(), c->reference);
        } else {
            target.log(felt_level(), "%s", felt());
        }
        if (seen_by_area()) {
            game().map.area_log(target, Character(), target->x, target->y, 2, seen(), target->name);
        } else {
            c.log(1, seen(), target->name);
        }
        target.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), chlog_on(), target->name);
        target.show_effect(FX_GOODMAGIC);
    } else {
        if (!give(c)) {
            return 0;
        }
        c.log(1, "%s", felt());
        c.hear_sound(c.sound_of(SND_CAST));
        if (c.is_player()) {
            chlog(c.nr(), "%s", chlog_self());
        }
        c.show_effect(FX_GOODMAGIC);
    }

    c.show_effect(FX_CASTERMAGIC);

    return 1;
}

#endif
