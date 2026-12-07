/*
 * MiscMotion (game/motions/misc/misc_motion.h).
 */
#include "core/server.h"
#include "game/motions/misc/misc_motion.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "app/game_log.h"

void MiscMotion::end(Character c) const
{
    if (const Action *a = action_by_code(c->status2)) {
        a->finish(c);
    } else {
        xlog("plr_misc (act.cpp): unknown status2 %d for char %d", c->status2, c.nr());
        c->cerrno = ERR_FAILED;
    }
}
