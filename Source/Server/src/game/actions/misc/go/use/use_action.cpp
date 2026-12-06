/*
 * UseAction's steps (game/actions/misc/go/use/use_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/go/use/use_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void UseAction::finish(Character cn) const
{
    int m, in;

    game().map.notice_see(cn);

    if (cn->dir == DX_UP && cn->y > 0) {
        m = XY2M(cn->x, cn->y) - MAPX;
    } else if (cn->dir == DX_DOWN && cn->y < MAPY - 1) {
        m = XY2M(cn->x, cn->y) + MAPX;
    } else if (cn->dir == DX_LEFT && cn->x > 0) {
        m = XY2M(cn->x, cn->y) - 1;
    } else if (cn->dir == DX_RIGHT && cn->x < MAPX - 1) {
        m = XY2M(cn->x, cn->y) + 1;
    } else {
        cn->cerrno = ERR_FAILED;
        return;
    }

    in = Tile(m)->it;
    if (!in) {
        cn->cerrno = ERR_FAILED;
        return;
    }
    if (!(Item(in)->flags & (IF_USE | IF_USESPECIAL))) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    Item(in).use(cn, false); // sets cerrno
}

int UseAction::go(Character c, int x, int y) const
{
    return c.go_use(x, y);
}

/* using a mine wall goes on: the NPC keeps digging */
bool UseAction::keeps_at_it(int x, int y) const
{
    int m, in;

    if (x < 0 || x >= MAPX || y < 0 || y >= MAPY) {
        x = y = 0;
    }

    m = XY2M(x, y);
    in = Tile(m)->it;

    return in && Item(in)->driver == IDR_MINEWALL;
}
