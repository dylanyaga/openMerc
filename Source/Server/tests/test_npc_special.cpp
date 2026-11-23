/*
 * The special NPC behaviour tables (npc_special.cpp).
 */
#include "testutil.h"

#include "core/server.h"
#include "game/npc/npc.h"
#include "game/npc/npc_special.h"

TEST_CASE("npc special: drivers by NPD_SPECIAL number")
{
    REQUIRE(npc_special(NSP_STUNRUN));
    CHECK(npc_special(NSP_STUNRUN)->high == npc_stunrun_high);
    CHECK(npc_special(NSP_STUNRUN)->low == npc_stunrun_low);
    CHECK(npc_special(NSP_STUNRUN)->msg == npc_stunrun_msg);
    REQUIRE(npc_special(NSP_CITYATTACK));
    CHECK(npc_special(NSP_CITYATTACK)->high == npc_cityattack_high);
    REQUIRE(npc_special(NSP_MALTE));
    CHECK(npc_special(NSP_MALTE)->msg == npc_malte_msg);
    CHECK(npc_special(NSP_NONE) == nullptr);
    CHECK(npc_special(4) == nullptr);
    CHECK(npc_special(-1) == nullptr);
}

TEST_CASE("npc special: sub-drivers with a see hook")
{
    REQUIRE(npc_special_sub(NSS_OUTPOSTGUARD));
    CHECK(npc_special_sub(NSS_OUTPOSTGUARD)->see != nullptr);
    REQUIRE(npc_special_sub(NSS_CITYGUARD));
    CHECK(npc_special_sub(NSS_CITYGUARD)->see != nullptr);
    REQUIRE(npc_special_sub(NSS_SHIVA));
    CHECK(npc_special_sub(NSS_SHIVA)->see == nullptr); /* a property, checked elsewhere */
    CHECK(npc_special_sub(NSS_NONE) == nullptr);
    CHECK(npc_special_sub(6) == nullptr);
}
