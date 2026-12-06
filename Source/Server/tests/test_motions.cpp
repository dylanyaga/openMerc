/*
 * The animation (act.cpp's motions[]): when a motion's last frame is
 * done, the character shows an idle frame for its facing (or whatever it
 * starts next), never the motion's restart frame: think() puts the idle
 * frame in before anything else can read the status, so the restart
 * value never reaches a client.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/game.h"
#include "game/actions/action.h"
#include "characterize.h"

TEST_CASE("motions: after a motion's last frame the status is the idle frame, never the restart")
{
    OpenWorld w;
    srandom(1);
    game().item_pool.init();
    ensure_see_map();
    const int cn = 1; /* Dorun, a player with no orders */
    /* the last frame of every motion: walks, turns, misc actions */
    const int lasts[] = {23,  31,  39,  47,  59,  71,  83,  95,  99,  103, 107, 111, 115, 119,
                         123, 127, 131, 135, 139, 143, 147, 151, 155, 159, 167, 175, 183, 191};
    /* the idle frame for each facing (Character::reset_status) */
    const int idle[9] = {-1, 3, 2, 0, 1, 4, 5, 6, 7}; /* by DX_: right, left, up, down, lu, ld, ru, rd */

    for (int last : lasts) {
        stand(cn, 600, 600); /* the walks step onto a free tile around it */
        Character c(cn);
        c->speed = 0; /* a frame every tick */
        c->dir = DX_DOWN;
        c->status = (short)last;
        c->status2 = ACT_BOW; /* the misc motions end with a bow: no target needed */
        c->goto_x = 0;
        c->attack_cn = 0;
        c->misc_action = DR_IDLE;
        c->use_nr = 0;
        c->skill_nr = 0;
        c->stunned = 0;

        c.act();

        INFO("last frame " << last << ", facing " << (int)c->dir << ", status " << c->status);
        REQUIRE(c->dir >= DX_RIGHT);
        REQUIRE(c->dir <= DX_RIGHTDOWN);
        CHECK(v(c->status) == idle[c->dir]);
        game().map.remove(c);
    }
}
