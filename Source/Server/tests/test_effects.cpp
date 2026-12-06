/*
 * The effect chain (effect_kind.cpp).
 */
#include "testutil.h"

#include <set>

#include "core/server.h"
#include "game/effects/effect_kind.h"

static int position(int type)
{
    for (int i = 0; i < effect_chain_len; i++) {
        if (effect_chain[i].type == type) {
            return i;
        }
    }
    return -1;
}

TEST_CASE("effects: every type once, with a kind")
{
    std::set<int> seen;

    CHECK(effect_chain_len == 12);
    for (int i = 0; i < effect_chain_len; i++) {
        CHECK(effect_chain[i].kind != nullptr);
        CHECK(seen.insert(effect_chain[i].type).second);
    }
}

TEST_CASE("effects: a respawn timer that turns into a mist runs the mist the same tick")
{
    /* the order the original chain of ifs had (see effect_kind.h) */
    CHECK(position(FX_RESPAWNTIMER) >= 0);
    CHECK(position(FX_RESPAWNTIMER) < position(FX_RESPAWNMIST));
    CHECK(position(FX_INJURED) == 0);
    CHECK(position(FX_TELEPORTMIST) == effect_chain_len - 1);
}
