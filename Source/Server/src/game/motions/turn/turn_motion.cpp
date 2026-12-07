/*
 * TurnMotion (game/motions/turn/turn_motion.h).
 */
#include "core/server.h"
#include "game/motions/turn/turn_motion.h"
#include "app/game.h"
#include "game/npc/driver.h"

void TurnMotion::end(Character c) const
{
    game().map.notice_see(c);
    c->dir = dir_;
    c->cerrno = ERR_SUCCESS;
}
