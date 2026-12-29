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
 * BrainBase's shared steps (game/npc/brains/brain_base.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/brain_base.h"
#include "app/game.h"

int BrainBase::heal_self(Npc npc)
{
    // heal us if we're hurt
    if (npc->a_hp < npc->hp[ST_TOTAL] * 600) {
        if (npc.try_spell(npc, SK_HEAL)) {
            return 1;
        }
    }

    return 0;
}

/* the next of its own spells that it lacks: with plenty of mana Bless comes first, else last; 1: cast */
static int shield_itself(Npc npc)
{
    if (npc->a_mana > 75000 && npc.try_spell(npc, SK_BLESS)) {
        return 1;
    }
    for (int spell : {SK_PROTECT, SK_MSHIELD, SK_ENHANCE, SK_BLESS}) {
        if (npc.try_spell(npc, spell)) {
            return 1;
        }
    }
    return 0;
}

int BrainBase::spells_on_self(Npc npc)
{
    // generic spell management
    if (npc->a_mana > npc->mana[ST_TOTAL] * 850 && npc->skill[SK_MEDIT][ST_BARE]) {
        return shield_itself(npc);
    }

    return 0;
}

int BrainBase::fight_spells(Npc npc, Character co)
{
    if (co && globals()->ticker > npc->npc_state.stun_time && npc.try_spell(co, SK_STUN)) {
        npc->npc_state.stun_time = globals()->ticker + npc->skill[SK_STUN][ST_TOTAL] + 18 * 8;
        return 1;
    }
    if (shield_itself(npc)) {
        return 1;
    }
    if (co && npc.try_spell(co, SK_CURSE)) {
        return 1;
    }
    if (co && globals()->ticker > npc->npc_state.ghost_time + seconds(10) && npc.try_spell(co, SK_GHOST)) {
        npc->npc_state.ghost_time = globals()->ticker;
        return 1;
    }

    if (co && co->armor + 5 > npc->weapon) // blast always if we cannot hurt him otherwise
    {
        if (npc.try_spell(co, SK_BLAST)) {
            return 1;
        }
    }

    return 0;
}

void BrainBase::take_closer_enemy(Npc npc, Character co)
{
    Character target(npc->attack_cn);

    if (npc.group() != co.group()) {
        if (!target || npc.distance_to(co) < npc.distance_to(target)) {
            npc->attack_cn = co.nr();
            npc.stop_walking();
        }
    }
}
