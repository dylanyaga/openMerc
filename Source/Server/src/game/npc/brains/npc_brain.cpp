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
 * The NPC brains by NPD_SPECIAL number, and NpcBrain's message dispatch and
 * default handlers (game/npc/brains/npc_brain.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/unknown_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "app/game_log.h"

namespace {

const GenericBrain generic;
const StunrunBrain stunrun;
const CityAttackBrain cityattack;
const MalteBrain malte;
const UnknownBrain unknown;

const NpcBrain *const brains[] = {
        /* NSP_NONE */ &generic,
        /* NSP_STUNRUN */ &stunrun,
        /* NSP_CITYATTACK */ &cityattack,
        /* NSP_MALTE */ &malte,
};
static_assert(NSP_NONE == 0 && NSP_STUNRUN == 1 && NSP_CITYATTACK == 2 && NSP_MALTE == 3,
              "brains[] follows the NSP_ numbers");

} // namespace

int NpcBrain::msg(Npc npc, int type, int dat1, int dat2, int dat3, int dat4) const
{
    switch (type) {
    case NT_GOTHIT:
        return on_got_hit(npc, Character(dat1), dat2);
    case NT_GOTMISS:
        return on_got_miss(npc, Character(dat1));
    case NT_DIDHIT:
        return on_did_hit(npc, Character(dat1), dat2);
    case NT_DIDMISS:
        return on_did_miss(npc, Character(dat1));
    case NT_DIDKILL:
        return on_did_kill(npc, Character(dat1));
    case NT_GOTEXP:
        return on_got_exp(npc, dat1);
    case NT_SEEKILL:
        return on_see_kill(npc, Character(dat1), Character(dat2));
    case NT_SEEHIT:
        return on_see_hit(npc, Character(dat1), Character(dat2));
    case NT_SEEMISS:
        return on_see_miss(npc, Character(dat1), Character(dat2));
    case NT_GIVE:
        return on_give(npc, Character(dat1), dat2, dat3);
    case NT_SEE:
        return on_see(npc, Character(dat1));
    case NT_DIED:
        return on_died(npc, Character(dat1));
    case NT_SHOUT:
        return on_shout(npc, Character(dat1), dat2, dat3, dat4);
    case NT_HITME:
        return on_hit_me(npc, Character(dat1));
    default:
        xlog("Unknown NPC message for %d (%s): %d", npc.nr(), npc->name, type);
        return 0;
    }
}

int NpcBrain::on_got_hit(Npc, Character, int) const
{
    return 0;
}

int NpcBrain::on_got_miss(Npc, Character) const
{
    return 0;
}

int NpcBrain::on_did_hit(Npc, Character, int) const
{
    return 0;
}

int NpcBrain::on_did_miss(Npc, Character) const
{
    return 0;
}

int NpcBrain::on_did_kill(Npc, Character) const
{
    return 0;
}

int NpcBrain::on_got_exp(Npc, int) const
{
    return 0;
}

int NpcBrain::on_see_kill(Npc, Character, Character) const
{
    return 0;
}

int NpcBrain::on_see_hit(Npc, Character, Character) const
{
    return 0;
}

int NpcBrain::on_see_miss(Npc, Character, Character) const
{
    return 0;
}

int NpcBrain::on_give(Npc, Character, int, int) const
{
    return 0;
}

int NpcBrain::on_see(Npc, Character) const
{
    return 0;
}

int NpcBrain::on_died(Npc, Character) const
{
    return 0;
}

int NpcBrain::on_shout(Npc, Character, int, int, int) const
{
    return 0;
}

int NpcBrain::on_hit_me(Npc, Character) const
{
    return 0;
}

const NpcBrain &npc_brain(int nr)
{
    if (nr < 0 || nr >= (int)(sizeof(brains) / sizeof(brains[0]))) {
        return unknown;
    }
    return *brains[nr];
}

const NpcBrain &npc_brain(Character npc)
{
    return npc_brain((int)npc->data[NPD_SPECIAL]);
}
