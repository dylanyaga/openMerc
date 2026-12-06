/*
 * GiveAction's steps (game/actions/misc/go/give/give_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/go/give/give_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void GiveAction::finish(Character cn) const
{
    int co, x, y;

    game().map.notice_see(cn);

    if (cn.is_building() && !cn.hand().empty()) { // a build marker or template in the hand, not an item
        cn->cerrno = ERR_FAILED;
        return;
    }

    x = cn->x;
    y = cn->y;

    switch (cn->dir) {
    case DX_UP:
        y--;
        break;
    case DX_DOWN:
        y++;
        break;
    case DX_LEFT:
        x--;
        break;
    case DX_RIGHT:
        x++;
        break;
    default:
        xlog("plr_give (act.cpp): Unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    cn.give_held_to(Character(co));
    storage().transfer(cn.nr(), co);
}

int GiveAction::go(Character c, int target1, int) const
{
    return c.go_give(Character(target1)); /* the one to give to */
}
