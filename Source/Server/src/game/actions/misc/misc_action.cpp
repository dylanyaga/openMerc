/*
 * MiscAction's steps (game/actions/misc/misc_action.h).
 */
#include <stdio.h>
#include <string.h>

#include "core/server.h"
#include "core/entity.h"
#include "game/actions/misc/misc_action.h"
#include "core/helper.h"
#include "storage/storage.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"
#include "game/skills/skill_driver.h"

void MiscAction::start(Character cn) const
{
    if (simple_first() && cn.has(CF_SIMPLE)) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    cn->cerrno = ERR_NONE;

    if (needs_flee() && (!cn.can_flee() || cn.has(CF_SIMPLE))) {
        cn->cerrno = ERR_FAILED;
        return;
    }

    start_toward_front(cn, code());
}
