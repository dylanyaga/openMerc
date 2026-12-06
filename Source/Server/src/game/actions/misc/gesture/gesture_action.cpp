/*
 * GestureAction's steps (game/actions/misc/gesture/gesture_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/gesture/gesture_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void GestureAction::follow(Character c) const
{
    if (c.turn_straight()) {
        return;
    }

    gesture(c); // HACK!! this should go through npc_actions.cpp like moveto!
    c->misc_action = DR_IDLE;
    c->cerrno = ERR_NONE;
    c->last_action = ERR_SUCCESS;
}
