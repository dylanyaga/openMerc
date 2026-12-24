/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * A good spell on oneself or a chosen target: the parts a targeted spell
 * has (Targeted), and the one way all of them are used (opening, target,
 * sight, exhaustion, mana, focus, cast, exhaustion) and tell the target,
 * the caster and the log (tell_good).
 */
#ifndef OPENMERC_SKILLS_TARGETED_H
#define OPENMERC_SKILLS_TARGETED_H

#include "Common/spell_visuals.h"
#include "core/entity.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell.h"

/* whom a targeted spell goes to */
enum class Aim {
    self,     /* the caster */
    any,      /* the chosen target (skill_target1), else the caster */
    friendly, /* the same, but the caster instead of anyone not a player or
                 the caster's own ghost companion (player_or_ghost) */
};

struct Targeted {
    /* the skill: its level is the power */
    int skill;
    Aim aim = Aim::friendly;
    /* the mana, and the ticks of exhaustion after it */
    int cost;
    int exhaust;
    /* before anything else; false: c doesn't cast (it says why, if at all) */
    bool (*opening)(Character c) = nullptr;

    /* the texts; "%s" is the caster's reference in failed_seen and
       cast_on_you, the target's name in seen and chlog_on */
    /* to a target who senses a failed cast */
    const char *failed_seen = nullptr;
    /* to a target who senses the caster */
    const char *cast_on_you;
    /* to a target who doesn't, and to a caster on himself */
    const char *felt;
    /* the log level of felt for another target */
    int felt_level = 0;
    /* to the caster (or the area) about another target */
    const char *seen;
    /* seen goes to everyone around the target, not the caster */
    bool seen_by_area = false;
    /* the caster's chlog line casting on another, and on himself (players only) */
    const char *chlog_on;
    const char *chlog_self;
    /* the picture the target is shown (SPELL_VISUAL_*, none = the plain glow) */
    int visual = 0;

    /* c uses spell s, which has these parts */
    void use(const Spell &s, Character c) const;
    /* the spell on target: give(who) puts it on (false: it didn't take),
       then the target, the caster and the log are told; 1 = it took */
    template <class Give> int tell_good(Character c, Character target, int power, Give give) const;
};

template <class Give> int Targeted::tell_good(Character c, Character target, int power, Give give) const
{
    if (c != target) {
        if (!give(target)) {
            return 0;
        }
        if (target->skill[SK_SENSE][ST_TOTAL] + 10 > power) {
            target.log(1, "%s", filled(cast_on_you, {c->reference}).c_str());
        } else {
            target.log(felt_level, "%s", felt);
        }
        if (seen_by_area) {
            game().map.area_log(target, Character(), target->x, target->y, 2, "%s",
                                filled(seen, {target->name}).c_str());
        } else {
            c.log(1, "%s", filled(seen, {target->name}).c_str());
        }
        target.hear_sound(c.sound_of(SND_CAST));
        c.hear_sound(c.sound_of(SND_CAST));
        chlog(c.nr(), "%s", filled(chlog_on, {target->name}).c_str());
        target.show_effect(FX_GOODMAGIC);
        target.show_spell_visual(visual);
        if (visual != 0) {
            c.show_spell_visual(visual | SPELL_VISUAL_CASTER);
        }
    } else {
        if (!give(c)) {
            return 0;
        }
        c.log(1, "%s", felt);
        c.hear_sound(c.sound_of(SND_CAST));
        if (c.is_player()) {
            chlog(c.nr(), "%s", chlog_self);
        }
        c.show_effect(FX_GOODMAGIC);
        c.show_spell_visual(visual);
    }

    c.show_effect(FX_CASTERMAGIC);

    return 1;
}

#endif
