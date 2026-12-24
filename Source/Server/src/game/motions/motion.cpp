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
#include <algorithm>
#include <array>
#include <utility>

#include "core/server.h"
#include "game/motions/motion.h"
#include "game/actions/action.h"
#include "game/npc/driver.h"
#include "app/game.h"
#include "app/game_log.h"

namespace {

/* one object of the class for each row of its kind */
template <class M, CharMotion::Kind KIND>
constexpr auto made_of = [] {
    constexpr auto of_kind = [](const CharMotion &m) {
        return m.kind == KIND;
    };
    constexpr size_t first = std::ranges::find_if(CHAR_MOTIONS, of_kind) - CHAR_MOTIONS.begin();
    constexpr size_t count = std::ranges::count_if(CHAR_MOTIONS, of_kind);

    return []<size_t... I>(std::index_sequence<I...>) {
        return std::array<M, count>{M(CHAR_MOTIONS[first + I])...};
    }(std::make_index_sequence<count>{});
}();

constexpr auto &walks = made_of<WalkMotion, CharMotion::Kind::Walk>;
constexpr auto &turns = made_of<TurnMotion, CharMotion::Kind::Turn>;
constexpr auto &acts = made_of<MiscMotion, CharMotion::Kind::Act>;

/* the Motion of each frame (nullptr: idle or none) */
constexpr auto by_frame = [] {
    std::array<const Motion *, CHAR_STATUSES> at{};
    const auto put = [&at](const auto &motions) {
        for (const Motion &m : motions) {
            for (int f = m.first(); f <= m.last(); f++) {
                at[(size_t)f] = &m;
            }
        }
    };

    put(walks);
    put(turns);
    put(acts);
    return at;
}();

} // namespace

const Motion *motion_at(int frame)
{
    return frame >= 0 && frame < CHAR_STATUSES ? by_frame[(size_t)frame] : nullptr;
}

const WalkMotion *walk_motion(int dir)
{
    for (const WalkMotion &w : walks) {
        if (w.dir() == dir) {
            return &w;
        }
    }
    return nullptr;
}

const TurnMotion *turn_motion(int from, int to)
{
    for (const TurnMotion &t : turns) {
        if (t.from() == from && t.to() == to) {
            return &t;
        }
    }
    return nullptr;
}

void WalkMotion::end(Character c) const
{
    game().map.remove(c);
    c->frx = c->x;
    c->fry = c->y;
    c->x += dx();
    c->y += dy();
    c->tox = c->x;
    c->toy = c->y;
    game().map.place(c);
    c->cerrno = ERR_SUCCESS;
}

void TurnMotion::end(Character c) const
{
    game().map.notice_see(c);
    c->dir = to();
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
    for (const MiscMotion &m : acts) {
        if (m.dir() == dir) {
            return &m;
        }
    }
    return nullptr;
}

int idle_status(int dir)
{
    for (const CharMotion &m : CHAR_MOTIONS) {
        if (m.kind == CharMotion::Kind::Stand && m.to == dir) {
            return m.first;
        }
    }
    return 0;
}
