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
 * The NPC sights by npc.special_sub number (game/npc/sights/npc_sight.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"

namespace {

const CityGuardSight outpostguard(0);
const CityGuardSight cityguard(1);

const NpcSight *const sights[] = {
        /* NSS_NONE */ nullptr,
        /* NSS_OUTPOSTGUARD */ &outpostguard,
        /* NSS_SHIVA */ nullptr,
        /* NSS_CITYGUARD */ &cityguard,
        /* NSS_FLAME */ nullptr,
        /* NSS_UNIQUEWARN */ nullptr,
};
static_assert(NSS_OUTPOSTGUARD == 1 && NSS_CITYGUARD == 3 && NSS_UNIQUEWARN == 5, "sights[] follows the NSS_ numbers");

} // namespace

const NpcSight *npc_sight(int nr)
{
    if (nr < 1 || nr >= (int)(sizeof(sights) / sizeof(sights[0]))) {
        return nullptr;
    }
    return sights[nr];
}
