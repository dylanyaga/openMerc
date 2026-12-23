/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The motions by frame (game/motions/motion.h).
 */
#include <array>

#include "core/server.h"
#include "game/motions/motion.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"

namespace {

constexpr WalkMotion walk_up(16, 23, DX_UP, 0, -1);
constexpr WalkMotion walk_down(24, 31, DX_DOWN, 0, 1);
constexpr WalkMotion walk_left(32, 39, DX_LEFT, -1, 0);
constexpr WalkMotion walk_right(40, 47, DX_RIGHT, 1, 0);
constexpr WalkMotion walk_leftup(48, 59, DX_LEFTUP, -1, -1);
constexpr WalkMotion walk_leftdown(60, 71, DX_LEFTDOWN, -1, 1);
constexpr WalkMotion walk_rightup(72, 83, DX_RIGHTUP, 1, -1);
constexpr WalkMotion walk_rightdown(84, 95, DX_RIGHTDOWN, 1, 1);

/* one eighth of a turn: its frames, the facing it starts from and the
   one it ends in */
constexpr TurnMotion turn_rightup_to_right(108, 111, DX_RIGHTUP, DX_RIGHT);
constexpr TurnMotion turn_rightdown_to_right(124, 127, DX_RIGHTDOWN, DX_RIGHT);
constexpr TurnMotion turn_leftup_to_left(100, 103, DX_LEFTUP, DX_LEFT);
constexpr TurnMotion turn_leftdown_to_left(116, 119, DX_LEFTDOWN, DX_LEFT);
constexpr TurnMotion turn_leftup_to_up(132, 135, DX_LEFTUP, DX_UP);
constexpr TurnMotion turn_rightup_to_up(148, 151, DX_RIGHTUP, DX_UP);
constexpr TurnMotion turn_leftdown_to_down(140, 143, DX_LEFTDOWN, DX_DOWN);
constexpr TurnMotion turn_rightdown_to_down(156, 159, DX_RIGHTDOWN, DX_DOWN);
constexpr TurnMotion turn_left_to_leftup(128, 131, DX_LEFT, DX_LEFTUP);
constexpr TurnMotion turn_up_to_leftup(96, 99, DX_UP, DX_LEFTUP);
constexpr TurnMotion turn_left_to_leftdown(136, 139, DX_LEFT, DX_LEFTDOWN);
constexpr TurnMotion turn_down_to_leftdown(112, 115, DX_DOWN, DX_LEFTDOWN);
constexpr TurnMotion turn_right_to_rightup(144, 147, DX_RIGHT, DX_RIGHTUP);
constexpr TurnMotion turn_up_to_rightup(104, 107, DX_UP, DX_RIGHTUP);
constexpr TurnMotion turn_right_to_rightdown(152, 155, DX_RIGHT, DX_RIGHTDOWN);
constexpr TurnMotion turn_down_to_rightdown(120, 123, DX_DOWN, DX_RIGHTDOWN);

constexpr MiscMotion misc_up(160, 167);
constexpr MiscMotion misc_down(168, 175);
constexpr MiscMotion misc_left(176, 183);
constexpr MiscMotion misc_right(184, 191);

constexpr const WalkMotion *walks[] = {&walk_up,     &walk_down,     &walk_left,    &walk_right,
                                       &walk_leftup, &walk_leftdown, &walk_rightup, &walk_rightdown};

constexpr const TurnMotion *turns[] = {
        &turn_rightup_to_right, &turn_rightdown_to_right, &turn_leftup_to_left,     &turn_leftdown_to_left,
        &turn_leftup_to_up,     &turn_rightup_to_up,      &turn_leftdown_to_down,   &turn_rightdown_to_down,
        &turn_left_to_leftup,   &turn_up_to_leftup,       &turn_left_to_leftdown,   &turn_down_to_leftdown,
        &turn_right_to_rightup, &turn_up_to_rightup,      &turn_right_to_rightdown, &turn_down_to_rightdown};

constexpr const Motion *motions[] = {&walk_up,
                                     &walk_down,
                                     &walk_left,
                                     &walk_right,
                                     &walk_leftup,
                                     &walk_leftdown,
                                     &walk_rightup,
                                     &walk_rightdown,
                                     &turn_rightup_to_right,
                                     &turn_rightdown_to_right,
                                     &turn_leftup_to_left,
                                     &turn_leftdown_to_left,
                                     &turn_leftup_to_up,
                                     &turn_rightup_to_up,
                                     &turn_leftdown_to_down,
                                     &turn_rightdown_to_down,
                                     &turn_left_to_leftup,
                                     &turn_up_to_leftup,
                                     &turn_left_to_leftdown,
                                     &turn_down_to_leftdown,
                                     &turn_right_to_rightup,
                                     &turn_up_to_rightup,
                                     &turn_right_to_rightdown,
                                     &turn_down_to_rightdown,
                                     &misc_up,
                                     &misc_down,
                                     &misc_left,
                                     &misc_right};

/* the frames there are: idle 0-7, the motions 16-191 */
constexpr int MAXFRAME = 192;

/* the Motion of each frame (nullptr: idle or none) */
constexpr auto by_frame = [] {
    std::array<const Motion *, MAXFRAME> at{};
    for (const Motion *m : motions) {
        for (int f = m->first(); f <= m->last(); f++) {
            at[f] = m;
        }
    }
    return at;
}();

} // namespace

const Motion *motion_at(int frame)
{
    return frame >= 0 && frame < MAXFRAME ? by_frame[frame] : nullptr;
}

const WalkMotion *walk_motion(int dir)
{
    for (const WalkMotion *w : walks) {
        if (w->dir() == dir) {
            return w;
        }
    }
    return nullptr;
}

const TurnMotion *turn_motion(int from, int to)
{
    for (const TurnMotion *t : turns) {
        if (t->from() == from && t->to() == to) {
            return t;
        }
    }
    return nullptr;
}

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

void TurnMotion::end(Character c) const
{
    game().map.notice_see(c);
    c->dir = to_;
    c->cerrno = ERR_SUCCESS;
}

void MiscMotion::end(Character c) const
{
    if (const Action *a = action_by_code(c->status2)) {
        a->finish(c);
    } else {
        xlog("plr_misc (act.cpp): unknown status2 %d for char %d", c->status2, c.nr());
        c->cerrno = ERR_FAILED;
    }
}

const MiscMotion *misc_motion(int dir)
{
    switch (dir) {
    case DX_UP:
        return &misc_up;
    case DX_DOWN:
        return &misc_down;
    case DX_LEFT:
        return &misc_left;
    case DX_RIGHT:
        return &misc_right;
    default:
        return nullptr;
    }
}

int idle_status(int dir)
{
    /* up, down, left, right, then the diagonals, by DX_ code */
    static const int frames[] = {0, 3, 2, 0, 1, 4, 5, 6, 7};

    return dir >= 0 && dir < (int)ARRAYSIZE(frames) ? frames[dir] : 0;
}
