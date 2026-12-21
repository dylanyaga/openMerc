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
 * The NPC brains and sights by number (npc_brain.cpp).
 */
#include "testutil.h"

#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"
#include "game/npc/frust.h"

TEST_CASE("npc brains: one per NSP_ number, the generic one for none, one that logs for the rest")
{
    CHECK(dynamic_cast<const GenericBrain *>(&npc_brain(NSP_NONE)));
    CHECK(dynamic_cast<const StunrunBrain *>(&npc_brain(NSP_STUNRUN)));
    CHECK(dynamic_cast<const CityAttackBrain *>(&npc_brain(NSP_CITYATTACK)));
    CHECK(dynamic_cast<const MalteBrain *>(&npc_brain(NSP_MALTE)));
    const NpcBrain *unknown = &npc_brain(4);
    CHECK_FALSE(dynamic_cast<const GenericBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const StunrunBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const CityAttackBrain *>(unknown));
    CHECK_FALSE(dynamic_cast<const MalteBrain *>(unknown));
    CHECK(&npc_brain(-1) == unknown);
    CHECK(&npc_brain(1000) == unknown);
}

TEST_CASE("npc sights: the two city guards have one, the property-only sub-drivers none")
{
    CHECK(dynamic_cast<const CityGuardSight *>(npc_sight(NSS_OUTPOSTGUARD)));
    CHECK(dynamic_cast<const CityGuardSight *>(npc_sight(NSS_CITYGUARD)));
    CHECK(npc_sight(NSS_OUTPOSTGUARD) != npc_sight(NSS_CITYGUARD));
    CHECK(npc_sight(NSS_SHIVA) == nullptr); /* a property, checked elsewhere */
    CHECK(npc_sight(NSS_FLAME) == nullptr);
    CHECK(npc_sight(NSS_UNIQUEWARN) == nullptr);
    CHECK(npc_sight(NSS_NONE) == nullptr);
    CHECK(npc_sight(6) == nullptr);
    CHECK(npc_sight(-1) == nullptr);
}

TEST_CASE("npc frustration: the offsets around the goal by the counter's base-5 digits")
{
    /* the old get_frust_x_off/get_frust_y_off: f % 5 and (f / 5) % 5 read as 0, 1, -1, 2, -2 */
    static const int table[5] = {0, 1, -1, 2, -2};
    for (int f = -30; f < 200; f++) {
        INFO("f = ", f);
        int dx = f % 5, dy = (f / 5) % 5;
        CHECK(frust_x(f) == (dx >= 0 ? table[dx] : 0));
        CHECK(frust_y(f) == (dy >= 0 ? table[dy] : 0));
    }
}
