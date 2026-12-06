/*
 * AttackAction's steps (game/actions/attack/attack_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/attack/attack_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void AttackAction::finish(Character cn) const
{
    int co, x, y;

    game().map.notice_see(cn);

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
        xlog("plr_attack (act.cpp): unknown dir %d for char %d", cn->dir, cn.nr());
        cn->cerrno = ERR_FAILED;
        return;
    }

    co = Tile::at(x, y)->ch;
    if (!co) {
        co = Tile::at(x, y)->to_ch;
    }
    if (!co) {
        co = cn->attack_cn;
        if (Character(co)->frx != x || Character(co)->fry != y) {
            co = 0;
        }
    }
    if (!co) {
        cn.log(2, "Your target moved away!\n");
        return;
    }

    if (cn->attack_cn == (unsigned int)co) {
        cn.attack(Character(co), surround);
    }
}

void AttackAction::start(Character cn) const
{
    start_toward_front(cn, code);
}
