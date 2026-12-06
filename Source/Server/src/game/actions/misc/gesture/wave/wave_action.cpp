/*
 * WaveAction's steps (game/actions/misc/gesture/wave/wave_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/gesture/wave/wave_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void WaveAction::finish(Character cn) const
{
    game().map.notice_see(cn);

    cn.log(2, "You wave happily.\n");
    game().map.area_log(cn, Character(), cn->x, cn->y, 1, "%s waves happily.\n", cn->reference);
    chlog(cn.nr(), "Waves");
    cn->cerrno = ERR_SUCCESS;
}

void WaveAction::gesture(Character c) const
{
    c.act_wave();
}
