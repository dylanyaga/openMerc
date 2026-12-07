/*
 * WalkMotion (game/motions/walk/walk_motion.h).
 */
#include "core/server.h"
#include "game/motions/walk/walk_motion.h"
#include "app/game.h"
#include "game/npc/driver.h"

void WalkMotion::end(Character c) const
{
    game().map.remove(c);
    c->frx = c->x;
    c->fry = c->y;
    c->x += dx_;
    c->y += dy_;
    c->tox = c->x;
    c->toy = c->y;
    game().map.place(c);
    c->cerrno = ERR_SUCCESS;
}
