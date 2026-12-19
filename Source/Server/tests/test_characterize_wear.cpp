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
 * Characterisation test for carried items wearing out (ItemTicker::age_carried,
 * item_tick.cpp): the ice egg and ice cloak melt (their own texts, and only
 * every 4th tick in the backpack), other always-ageing items grow old; in the
 * backpack, worn and held, until they are gone. Recorded on the code before
 * the ice behaviour moved into its item kind.
 */
#include "testutil.h"

#include <vector>

#include "core/server.h"
#include "app/game.h"

#include "characterize.h"

TEST_CASE("characterize: carried items wearing out, ice melting")
{
    OpenWorld w;
    srandom(7);
    game().item_pool.init();

    const int dorun = 1;
    int ordinary = 0; /* an always-ageing template that isn't ice */
    for (int n = 1; n < MAXTITEM && !ordinary; n++) {
        if (world.item_templates[n].used != USE_EMPTY && (world.item_templates[n].flags & IF_ALWAYSEXP1) &&
            world.item_templates[n].driver != IDR_ICE && world.item_templates[n].max_age[0]) {
            ordinary = n;
        }
    }
    REQUIRE(ordinary);
    int steady = 0; /* one that ages only when lit (IF_ALWAYSEXP2) or not at all */
    for (int n = 1; n < MAXTITEM && !steady; n++) {
        if (world.item_templates[n].used != USE_EMPTY && !(world.item_templates[n].flags & IF_ALWAYSEXP1) &&
            (world.item_templates[n].flags & IF_TAKE) && world.item_templates[n].max_age[1]) {
            steady = n;
        }
    }
    REQUIRE(steady);
    REQUIRE(world.item_templates[908].driver == IDR_ICE);
    REQUIRE(world.item_templates[909].driver == IDR_ICE);

    Listener ear(MAXPLAYER - 1);
    ear.attach(dorun);
    Digest d;
    Rng r(3);
    struct character &ch = world.chars[dorun];
    ch.flags &= ~(unsigned long long)CF_BUILDMODE;

    for (int temp : {908, 909, ordinary, steady}) {
        for (int where = 0; where < 3; where++) { /* backpack, worn, held */
            for (int round = 0; round < 3; round++) {
                for (int n = 0; n < MAXINV; n++) {
                    ch.item[n] = 0;
                }
                for (int n = 0; n < MAXWORN; n++) {
                    ch.worn[n] = 0;
                }
                ch.citem = 0;
                Item it = Item::create(temp);
                REQUIRE(it);
                it->carried = dorun;
                it->max_age[0] = (unsigned int)r.range(2, 9); /* the same steps, sooner */
                it->current_age[0] = 0;
                it->max_age[1] = (unsigned int)r.range(2, 9);
                it->current_age[1] = 0;
                it->active = r.next(3) == 0 ? 1000000 : 0; /* lit: the other age counts */
                it->damage_state = 0;
                if (where == 0) {
                    ch.item[r.next(MAXINV)] = it.nr();
                } else if (where == 1) {
                    ch.worn[WN_BODY] = it.nr();
                } else {
                    ch.citem = it.nr();
                }
                int in = it.nr();
                for (int tick = 0; tick < 400 && world.items[in].used != USE_EMPTY; tick++) {
                    game().item_ticker.age_carried(Character(dorun));
                    d.add(tick);
                    d.add(world.items[in].damage_state);
                    d.add((int)world.items[in].current_age[0]);
                    d.add((int)world.items[in].current_age[1]);
                }
                d.add(world.items[in].used);
                for (int n = 0; n < MAXINV; n++) {
                    d.add((int)ch.item[n]);
                }
                d.add((int)ch.worn[WN_BODY]);
                d.add((int)ch.citem);
                ear.fold(d);
                world.items[in].used = USE_EMPTY;
            }
        }
    }

    MESSAGE("wear digest ", d.h);
    CHECK(d.h == 13640449347693411851ULL);
}
