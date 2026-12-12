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
 * The effect chain (effect_kind.cpp).
 */
#include "testutil.h"

#include <set>
#include <string>

#include "core/server.h"
#include "game/effects/effect_kind.h"
#include "net/connection.h"

#include "characterize.h"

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

TEST_CASE("effects: #effect lists every active effect by its type's name")
{
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    for (int n = 0; n < MAXEFFECT; n++) {
        world.effects[n].used = USE_EMPTY;
    }
    /* every type, an unknown one on each side, and an empty slot between */
    const int types[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 13};
    int n = 1;
    for (int type : types) {
        if (n == 5) {
            n++; /* left empty */
        }
        world.effects[n].used = type == 3 ? USE_NONACTIVE : USE_ACTIVE;
        world.effects[n].type = type;
        world.effects[n].data[FXD_X] = 100 + n;
        world.effects[n].data[FXD_Y] = 200 + n;
        world.effects[n].data[FXD_TEMPLATE] = 300 + n;
        n++;
    }

    Character(litan).effectlist();
    std::string said = ear.text();
    std::erase(said, '\0'); /* each line's last packet is padded */
    CHECK(said == "  1: REMINJ \n"
                  "  2: RSPAWN (102,202 t=302)\n"
                  "  3: DTMIST \n"
                  "  4: TSTONE \n"
                  "  6: IMAGIC \n"
                  "  7: GMAGIC \n"
                  "  8: CMAGIC \n"
                  "  9: RSMIST \n"
                  " 10: MCREAT \n"
                  " 11: RSOBJT \n"
                  " 12: RQUEUE \n"
                  " 13: TRMIST \n"
                  " 14: ?????? \n"
                  " 15: ?????? \n");
}
