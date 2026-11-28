/*
 * The NPC brains and sights by number (npc_brain.cpp).
 */
#include "testutil.h"

#include "core/server.h"
#include "core/entity.h"
#include "game/npc/npc_brain.h"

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
