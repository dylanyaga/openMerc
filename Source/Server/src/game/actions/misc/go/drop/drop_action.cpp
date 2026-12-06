/*
 * DropAction's steps (game/actions/misc/go/drop/drop_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/go/drop/drop_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void DropAction::finish(Character cn) const
{
    int m, in, x, y, tmp, in2;

    game().map.notice_see(cn);

    if (cn.hand().empty()) {
        return;
    }
    int money = cn.hand().money();
    in = cn.hand().item().nr();
    if (!money && !in) { /* a builder's marker: no item to drop, the hand keeps it */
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

    if ((in2 = Tile(m)->it) != 0 && (Item(in2)->flags & IF_STEPACTION)) {
        Item(in2).step_on(cn);
        cn->cerrno = ERR_FAILED;
        return;
    }

    if (Tile(m)->ch || Tile(m)->to_ch || Tile(m)->it || (Tile(m)->flags & MF_MOVEBLOCK)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn.hand().clear();

    cn->cerrno = ERR_SUCCESS;
    cn.update();

    if (money) {
        tmp = money;
        in = Item::create(IT_BLANK).nr(); // blank template
        if (!in) {
            cn->cerrno = ERR_FAILED;
            return;
        }
        Item(in)->flags |= IF_TAKE | IF_LOOK | IF_MONEY;
        Item(in)->value = tmp;
        copy_text(Item(in)->reference, "some money");
        if (tmp > 999999) {
            copy_text(Item(in)->description, "A huge pile of gold coins");
            Item(in)->sprite[0] = 121;
        } else if (tmp > 99999) {
            copy_text(Item(in)->description, "A very large pile of gold coins");
            Item(in)->sprite[0] = 120;
        } else if (tmp > 9999) {
            copy_text(Item(in)->description, "A large pile of gold coins");
            Item(in)->sprite[0] = 41;
        } else if (tmp > 999) {
            copy_text(Item(in)->description, "A small pile of gold coins");
            Item(in)->sprite[0] = 40;
        } else if (tmp > 99) {
            copy_text(Item(in)->description, "Some gold coins");
            Item(in)->sprite[0] = 39;
        } else if (tmp > 9) {
            copy_text(Item(in)->description, "A pile of silver coins");
            Item(in)->sprite[0] = 38;
        } else if (tmp > 2) {
            copy_text(Item(in)->description, "A few silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 2) {
            copy_text(Item(in)->description, "A couple of silver coins");
            Item(in)->sprite[0] = 37;
        } else if (tmp == 1) {
            copy_text(Item(in)->description, "A lonely silver coin");
            Item(in)->sprite[0] = 37;
        }

        chlog(cn.nr(), "Dropped %dG %dS", tmp / 100, tmp % 100);
    } else {
        if (!Item(in).may_give()) {
            cn.log(0, "You are not allowed to do that!\n");
            cn.hand().hold(Item(in));
            cn->cerrno = ERR_FAILED;
            return;
        }
        chlog(cn.nr(), "Dropped %s", Item(in)->name);
    }

    Tile(m)->it = in;

    Item(in)->x = (short)x;
    Item(in)->y = (short)y;
    Item(in)->carried = 0;

    if (Item(in)->active) {
        if (Item(in)->light[1]) {
            game().map.add_light(x, y, Item(in)->light[1]);
        }
    } else {
        if (Item(in)->light[0]) {
            game().map.add_light(x, y, Item(in)->light[0]);
        }
    }
}

int DropAction::go(Character c, int x, int y) const
{
    return c.go_drop(x, y);
}
