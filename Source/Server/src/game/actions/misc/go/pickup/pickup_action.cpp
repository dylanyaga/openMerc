/*
 * PickupAction's steps (game/actions/misc/go/pickup/pickup_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/go/pickup/pickup_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void PickupAction::finish(Character cn) const
{
    int m, in, x, y, n;

    game().map.notice_see(cn);

    if (!cn.hand().empty()) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
        x = cn->x;
        y = cn->y - 1;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
        x = cn->x;
        y = cn->y + 1;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
        x = cn->x - 1;
        y = cn->y;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
        x = cn->x + 1;
        y = cn->y;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & IF_TAKE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    // support for money:
    if (Item(in)->flags & IF_MONEY) {
        cn->gold += Item(in)->value;

        cn.log(2, "You got %dG %dS\n", Item(in)->value / 100, Item(in)->value % 100);
        chlog(cn.nr(), "Took %dG %dS", Item(in)->value / 100, Item(in)->value % 100);

        Tile(m)->it = 0;

        Item(in)->used = USE_EMPTY;
        Item(in)->x = 0;
        Item(in)->y = 0;

        if (Item(in)->active) {
            if (Item(in)->light[1]) {
                game().map.add_light(x, y, -Item(in)->light[1]);
            }
        } else {
            if (Item(in)->light[0]) {
                game().map.add_light(x, y, -Item(in)->light[0]);
            }
        }
        return;
    }

    Tile(m)->it = 0;

    if (cn.is_player()) {
        for (n = 0; n < MAXINV; n++) {
            if (!cn->item[n]) {
                break;
            }
        }
        if (n < MAXINV) {
            cn->item[n] = in;
        } else {
            cn.hand().hold(Item(in));
        }
        chlog(cn.nr(), "Took %s", Item(in)->name);
    } else {
        cn.hand().hold(Item(in));
    }

    Item(in)->x = 0;
    Item(in)->y = 0;
    Item(in)->carried = cn.nr();

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, -Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, -Item(in)->light[0]);
        }
    }
}

int PickupAction::go(Character c, int x, int y) const
{
    return c.go_pick_up(x, y);
}
