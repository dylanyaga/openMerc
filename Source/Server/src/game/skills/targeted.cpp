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
 * Targeted (game/skills/targeted.h).
 */
#include "core/server.h"
#include "game/skills/targeted.h"
#include "game/effects/effect_kind.h"
#include "core/helper.h"
#include "app/game_log.h"
#include "game/skills/spell_steps.h"

void Targeted::use(const Spell &s, Character c) const
{
    if (opening && !opening(c)) {
        return;
    }

    Character target = c;
    if (aim != Aim::self) {
        target = Character(c->skill_target1);
        if (!target) {
            target = c;
        }

        if (!c.sees(target)) {
            c.log(0, "You cannot see your target.\n");
            return;
        }
    }

    if (is_exhausted(c)) {
        return;
    }

    if (aim == Aim::friendly && !c.player_or_ghost(target)) {
        c.log(0, "Changed target of spell from %s to %s.\n", target->name, c->name);
        target = c;
    }

    if (spellcost(c, cost)) {
        return;
    }
    if (chance(c, 18)) {
        if (c != target && target->skill[SK_SENSE][ST_TOTAL] > c->skill[skill][ST_TOTAL] + 5) {
            target.log(1, "%s", filled(failed_seen, {c->reference}).c_str());
        }
        return;
    }

    s.cast(c, target, c->skill[skill][ST_TOTAL]);

    add_exhaust(c, exhaust);
}
