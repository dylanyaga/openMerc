/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/stage.h"

#include <algorithm>
#include <cmath>

#include "Common/char_motion.h"
#include "draw/character_set.h"

namespace {

using Kind = CharMotion::Kind;

/* the kind of action behind the names in STAGE_MOTIONS, from the first action on: its place in the set */
constexpr int FIRST_ACTION = 3;
constexpr int ACTION_PLACE[] = {0, 2, 3, 1, 4, 5, 6, 7};

/* the side next to a way between two sides */
int side_of(int facing)
{
    switch (facing) {
    case DX_LEFTUP:
    case DX_RIGHTUP:
        return DX_UP;
    case DX_LEFTDOWN:
        return DX_LEFT;
    case DX_RIGHTDOWN:
        return DX_RIGHT;
    default:
        return facing;
    }
}

/* the picture in chains that shows most of what is to be seen from there */
int chained_picture(int facing)
{
    const bool south = facing == DX_RIGHT || facing == DX_RIGHTDOWN || facing == DX_DOWN || facing == DX_LEFTDOWN;

    return FIRST_CHAINED + (south ? 0 : 1);
}

void add(std::vector<int> &out, const CharMotion &m, int beyond = 0)
{
    for (int i = 0; i < m.pictures; i++) {
        out.push_back(m.picture + beyond + i);
    }
}

} // namespace

bool has_facing(int motion, int facing)
{
    if (motion == STAGE_IN_CHAINS) {
        return std::ranges::find(CHAINED_FACINGS, facing) != std::end(CHAINED_FACINGS);
    }
    return motion < FIRST_ACTION || side_of(facing) == facing;
}

std::vector<int> motion_pictures(int motion, int facing)
{
    std::vector<int> out;

    if (motion == STAGE_IN_CHAINS) {
        return {chained_picture(facing)};
    }
    if (motion == 2) { /* once round, eighth by eighth: the turns that lead on from where the last one ended */
        for (int eighth = 0, from = facing, came = 0; eighth < 8; eighth++) {
            for (const CharMotion &m : CHAR_MOTIONS) {
                if (m.kind == Kind::Turn && m.from == from && m.to != came) {
                    add(out, m);
                    came = from;
                    from = m.to;
                    break;
                }
            }
        }
        return out;
    }
    const Kind kind = motion == 0 ? Kind::Stand : motion == 1 ? Kind::Walk : Kind::Act;
    const int beyond = motion >= FIRST_ACTION ? ACT_PICTURES * ACTION_PLACE[motion - FIRST_ACTION] : 0;
    const int way = kind == Kind::Act ? side_of(facing) : facing;

    for (const CharMotion &m : CHAR_MOTIONS) {
        if (m.kind == kind && m.from == way) {
            add(out, m, beyond);
        }
    }
    return out;
}

void Stage::pass(double seconds)
{
    if (playing) {
        time += seconds * speed * PICTURES_A_SECOND;
    }
}

int Stage::picture(int way) const
{
    const std::vector<int> all = motion_pictures(motion, way);
    const auto count = (long)all.size();

    return all[(size_t)(((long)std::floor(time) % count + count) % count)];
}

void Stage::step(int by)
{
    playing = false;
    time = std::floor(time) + by;
}
