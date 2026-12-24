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
 * Hostile (game/skills/hostile.h).
 */
#include "core/server.h"
#include "game/skills/hostile.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

void Hostile::tell_failed(Character c, Character target, int level) const
{
    if (c != target && target->skill[SK_SENSE][ST_TOTAL] > level + 5) {
        target.log(0, "%s", filled(failed_seen, {c->reference}).c_str());
        if (!target.is_ignoring_spells()) {
            target.notice_got_miss(c);
        }
    }
}

bool Hostile::at_self(Character c, Character target) const
{
    if (c == target) {
        c.log(0, "%s", not_self);
        return true;
    }
    return false;
}

bool Hostile::in_sight(Character c, Character target)
{
    if (!c.sees(target)) {
        c.log(0, "You cannot see your target.\n");
        return false;
    }
    return true;
}

bool Hostile::may_attack(Character c, Character target)
{
    if (!c.may_attack(target, 1)) {
        chlog(c.nr(), "Prevented from attacking %s (%d)", target->name, target.nr());
        return false;
    }
    return true;
}

Character Hostile::target_of(Character c)
{
    Character target(c->skill_target1);
    if (target) {
        ;
    } else if (c->attack_cn != 0) {
        target = Character(c->attack_cn);
    } else {
        target = c;
    }
    return target;
}
