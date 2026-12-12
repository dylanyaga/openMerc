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
 * Dying (game/characters/combat.cpp Character::die): what happens to what a player
 * holds. The rest of combat is pinned by test_characterize_combat.cpp.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "app/game.h"

#include "characterize.h"

TEST_CASE("combat: a player dying with money in the hand: it goes to the purse first")
{
    OpenWorld w;
    game().item_pool.init();
    ensure_see_map();
    const int litan = 1344;

    int kept = 0, dropped = 0;
    for (int seed = 1; seed <= 40; seed++) { /* the purse goes to the grave or (guardian angel) stays */
        OpenWorld w2;
        srandom(seed);
        game().item_pool.init();
        stand(litan, 500, 500);
        struct character &me = world.chars[litan];
        me.gold = 500;
        me.citem = 0x80000000 | 1234;
        me.a_hp = 0;
        int angel = STATS_ITEM1 + 1;
        if (seed % 2) { /* half of the time a guardian angel saves about half */
            Rng r(seed);
            craft_item(angel, r, SK_WIMPY, IF_SPELL);
            world.items[angel].power = 100;
            world.items[angel].carried = litan;
            me.spell[0] = angel;
        }

        Character(litan).die(Character());

        int body = 0;
        for (int cn = 1; cn < MAXCHARS; cn++) {
            if (cn != litan && world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_BODY) &&
                world.chars[cn].data[CHD_CORPSEOWNER] == litan) {
                body = cn;
            }
        }
        REQUIRE(body);
        INFO("seed ", seed);
        CHECK(v(world.chars[litan].citem) == 0u);
        CHECK(v(world.chars[body].citem) == 0u);
        CHECK(v(world.chars[litan].gold) + v(world.chars[body].gold) == 1734);
        if (world.chars[litan].gold == 1734) {
            kept++;
        } else {
            dropped++;
        }
    }
    CHECK(kept > 0);
    CHECK(dropped > 0);
}
