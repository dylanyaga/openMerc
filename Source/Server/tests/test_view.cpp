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
 * What a client is shown at the map's top edge (ViewSync::update):
 * fields above the map's first row are drawn empty without being
 * compared with the map (the old code read before the map's start
 * there; see test_characterize_view.cpp for everything else).
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"

#include "characterize.h"

namespace {

/* the window's fields above the map (y < 0) that a variant visits: rows
   from ys_cut on, columns xs_cut .. TILEX - xe_cut - 1 */
void check_above(Connection &c, int cy, int ys_cut, int xs_cut, int xe_cut, const char *what)
{
    int count = 0;
    for (int row = ys_cut; row < TILEY; row++) {
        if (cy - TILEY / 2 + row >= 0) {
            break;
        }
        for (int col = xs_cut; col < TILEX - xe_cut; col++) {
            INFO(std::string(what), " row ", row, " col ", col);
            CHECK(v(c.smap[row * TILEX + col].ba_sprite) == SPR_EMPTY);
            count++;
        }
    }
    CHECK(count > 0);
}

void scribble_above(Connection &c, int cy)
{
    for (int row = 0; row < TILEY && cy - TILEY / 2 + row < 0; row++) {
        for (int col = 0; col < TILEX; col++) {
            c.smap[row * TILEX + col].ba_sprite = 4321;
        }
    }
}

} // namespace

TEST_CASE("view: fields above the map are drawn empty, in both variants")
{
    OpenWorld w;
    ensure_see_map();
    const int litan = 1344, x = 500, y = 3;

    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    Connection &c = ear.c;
    memset(&c.cpl, 0, sizeof(c.cpl));
    memset(c.smap, 0, sizeof(c.smap));
    memset(c.xmap, 0, sizeof(c.xmap));
    c.vx = c.vy = 0;
    c.state = LoginState::normal;

    world.chars[litan].used = USE_ACTIVE;
    world.chars[litan].x = world.chars[litan].tox = x;
    world.chars[litan].y = world.chars[litan].toy = y;
    world.chars[litan].flags &= ~CF_BUILDMODE;
    world.globals->load_avg = 0;

    /* the complete variant: once to see everything, then again with nothing
       changed: the fields above the map are redrawn empty anyway */
    game().view.update(ear.c);
    REQUIRE(c.vx == x);
    scribble_above(c, y);
    game().view.update(ear.c);
    check_above(c, y, 3, 2, 2, "complete");

    /* the speed-saving variant (load above 8000 with GF_SPEEDY): it clears
       every view on the way in, so draw once, then again */
    world.globals->flags |= GF_SPEEDY;
    world.globals->load_avg = 9000;
    game().view.update(ear.c);
    scribble_above(c, y);
    game().view.update(ear.c);
    check_above(c, y, 6, 2, 5, "fast");

    world.globals->load_avg = 0; /* leave the speed-saving mode again */
    game().view.update(ear.c);
    ear.c.tptr = 0;
}
