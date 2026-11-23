/*
 * The item behaviour table (item_behaviour.cpp).
 */
#include "testutil.h"

#include <set>

#include "core/server.h"
#include "game/items/items.h"
#include "game/items/item_behaviour.h"

TEST_CASE("item behaviour: handlers per driver")
{
    CHECK(item_behaviour(IDR_DOOR).use == use_door);
    CHECK(item_behaviour(IDR_INVISDOOR).use == use_door);
    CHECK(item_behaviour(IDR_LOCKPICK).use == use_lockpick);
    CHECK(item_behaviour(IDR_TRAP).step == step_trap);
    CHECK(item_behaviour(IDR_TRAP).step_off == step_trap_remove);
    CHECK(item_behaviour(IDR_TRAP).use == use_nothing); /* known, does nothing */
    CHECK(item_behaviour(IDR_ARENAGATE).step == step_portal_arena);
    CHECK(item_behaviour(IDR_ARENAGATE).step_off == nullptr);
    CHECK(item_behaviour(IDR_FLOORPORTAL).use == nullptr); /* only stepped on */
    CHECK(item_behaviour(IDR_BLOODPENTA).expire == expire_blood_penta);
    CHECK(item_behaviour(IDR_SPELLSCROLL).look == look_spell_scroll);
    CHECK(item_behaviour(IDR_EYECOLLECTOR).look == look_rat_eye);
    CHECK(item_behaviour(IDR_LAB9DOOR).use == use_lab9_door);
}

TEST_CASE("item behaviour: unknown drivers have no handlers")
{
    for (int nr : {-1, (int)IDR_NONE, (int)IDR_ICE, (int)IDR_CANDLE, (int)IDR_COUNT, 1000}) {
        const ItemBehaviour &b = item_behaviour(nr);

        INFO("driver ", nr);
        CHECK(b.use == nullptr);
        CHECK(b.step == nullptr);
        CHECK(b.step_off == nullptr);
        CHECK(b.expire == nullptr);
        CHECK(b.look == nullptr);
    }
    CHECK(use_nothing(0, 0) == 0);
}

TEST_CASE("item behaviour: every item template that is used through its driver has one")
{
    OpenWorld w;
    std::set<int> missing;

    for (int n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used == USE_EMPTY || !(world.item_templates[n].flags & IF_USESPECIAL)) {
            continue;
        }
        if (!item_behaviour(world.item_templates[n].driver).use) {
            missing.insert(world.item_templates[n].driver);
        }
    }
    /* the world data's known gaps (legacy, as in the old switch): some
	   templates are marked IF_USESPECIAL with no driver (0), a floor
	   portal (62, only stepped on) or a candle (70); using one logs
	   "Unknown use_driver" and does nothing. A new gap fails here. */
    CHECK(missing == std::set<int>{IDR_NONE, IDR_FLOORPORTAL, IDR_CANDLE});
}
