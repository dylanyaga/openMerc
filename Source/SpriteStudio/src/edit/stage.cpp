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

using Kind = StageMotion::Kind;

/* the side next to a way between two sides */
int action_facing(int facing)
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

/* the pictures of the set's motions of this kind that begin this way */
std::vector<int> pictures_of(CharMotion::Kind kind, int facing, int beyond = 0)
{
    std::vector<int> out;

    for (const CharMotion &m : CHAR_MOTIONS) {
        if (m.kind == kind && m.from == facing) {
            add(out, m, beyond);
        }
    }
    return out;
}

/* once round, eighth by eighth: the turns that lead on from where the last one ended */
std::vector<int> once_round(int facing)
{
    std::vector<int> out;

    for (int eighth = 0, from = facing, came = 0; eighth < 8; eighth++) {
        const auto on = std::ranges::find_if(CHAR_MOTIONS, [&](const CharMotion &m) {
            return m.kind == CharMotion::Kind::Turn && m.from == from && m.to != came;
        });

        add(out, *on);
        came = from;
        from = on->to;
    }
    return out;
}

} // namespace

bool has_facing(int motion, int facing)
{
    switch (STAGE_MOTIONS[motion].kind) {
    case Kind::InChains:
        return std::ranges::find(CHAINED_FACINGS, facing) != std::end(CHAINED_FACINGS);
    case Kind::Act:
        return action_facing(facing) == facing;
    default:
        return true;
    }
}

std::vector<int> motion_pictures(int motion, int facing)
{
    const StageMotion &m = STAGE_MOTIONS[motion];

    switch (m.kind) {
    case Kind::Stand:
        return pictures_of(CharMotion::Kind::Stand, facing);
    case Kind::Walk:
        return pictures_of(CharMotion::Kind::Walk, facing);
    case Kind::Turn:
        return once_round(facing);
    case Kind::Act:
        return pictures_of(CharMotion::Kind::Act, action_facing(facing), ACT_PICTURES * m.action);
    case Kind::InChains:
        break;
    }
    return {chained_picture(facing)};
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
