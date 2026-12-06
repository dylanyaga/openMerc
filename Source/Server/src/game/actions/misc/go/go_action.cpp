/*
 * GoAction's steps (game/actions/misc/go/go_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/go/go_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void GoAction::follow(Character c) const
{
    int target1 = c->misc_target1, target2 = c->misc_target2;
    int ret;

    ret = go(c, target1, target2);
    if (ret && !keeps_at_it(target1, target2)) {
        c->misc_action = DR_IDLE;
    }
    if (ret == -1) {
        c->last_action = ERR_FAILED;
    } else if (ret == 1) {
        c->last_action = ERR_SUCCESS;
    }
}
