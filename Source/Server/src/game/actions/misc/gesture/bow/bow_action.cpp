/*
 * BowAction's steps (game/actions/misc/gesture/bow/bow_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/gesture/bow/bow_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void BowAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.log(2, "You bow deeply.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s bows deeply.\n", cn->reference);
    chlog(cn.nr(), "Bows");
    cn->cerrno = ERR_SUCCESS;
}

void BowAction::gesture(Character c) const
{
    c.act_bow();
}
