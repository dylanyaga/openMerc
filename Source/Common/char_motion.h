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
 * What a character does, by its status: the status is the frame of a motion. The server moves it on at the ticks its
 * speed allows (Common/speed_table.h) and tells the client only when another motion begins; the client counts the frames
 * by itself. The numbers are in the stored records and on the wire, and the pictures lie in every character's set of
 * sprites in this order, so they never change. Shared by the server, the client and Studio.
 */
#ifndef OPENMERC_COMMON_CHAR_MOTION_H
#define OPENMERC_COMMON_CHAR_MOTION_H

#include <array>
#include <stddef.h>

#include "Common/character_codes.h"

struct CharMotion {
    enum class Kind {
        Stand,
        Walk,
        Turn,
        Act
    };

    Kind kind;
    int first, frames;     /* its statuses */
    int picture, pictures; /* where its pictures begin after the character's first one, and how many; an Act's: those of
                              the first group, ACT_PICTURES on for each following one */
    int from, to;          /* the facing it begins and ends with (DX_*) */
    int dx = 0, dy = 0;    /* the tile a walk leads to */

    constexpr int last() const
    {
        return first + frames - 1;
    }
};

inline constexpr int ACT_PICTURES = 32; /* of one kind of action, in its four facings */

namespace char_motion_table {

using Kind = CharMotion::Kind;

constexpr CharMotion stand(int n, int dir)
{
    return {Kind::Stand, n, 1, 8 * n, 1, dir, dir};
}
/* across a corner is a longer way, with the same eight pictures */
constexpr CharMotion walk(int n, int first, int frames, int dir, int dx, int dy)
{
    return {Kind::Walk, first, frames, 64 + 8 * n, 8, dir, dir, dx, dy};
}
/* one eighth */
constexpr CharMotion turn(int n, int from, int to)
{
    return {Kind::Turn, 96 + 4 * n, 4, 128 + 4 * n, 4, from, to};
}
/* an attack or another action towards the tile in front (what it is: the character's status2) */
constexpr CharMotion act(int n, int dir)
{
    return {Kind::Act, 160 + 8 * n, 8, 192 + 8 * n, 8, dir, dir};
}

} // namespace char_motion_table

inline constexpr auto CHAR_MOTIONS = [] {
    using namespace char_motion_table;

    return std::to_array<CharMotion>({
            stand(0, DX_UP),
            stand(1, DX_DOWN),
            stand(2, DX_LEFT),
            stand(3, DX_RIGHT),
            stand(4, DX_LEFTUP),
            stand(5, DX_LEFTDOWN),
            stand(6, DX_RIGHTUP),
            stand(7, DX_RIGHTDOWN),
            walk(0, 16, 8, DX_UP, 0, -1),
            walk(1, 24, 8, DX_DOWN, 0, 1),
            walk(2, 32, 8, DX_LEFT, -1, 0),
            walk(3, 40, 8, DX_RIGHT, 1, 0),
            walk(4, 48, 12, DX_LEFTUP, -1, -1),
            walk(5, 60, 12, DX_LEFTDOWN, -1, 1),
            walk(6, 72, 12, DX_RIGHTUP, 1, -1),
            walk(7, 84, 12, DX_RIGHTDOWN, 1, 1),
            turn(0, DX_UP, DX_LEFTUP),
            turn(1, DX_LEFTUP, DX_LEFT),
            turn(2, DX_UP, DX_RIGHTUP),
            turn(3, DX_RIGHTUP, DX_RIGHT),
            turn(4, DX_DOWN, DX_LEFTDOWN),
            turn(5, DX_LEFTDOWN, DX_LEFT),
            turn(6, DX_DOWN, DX_RIGHTDOWN),
            turn(7, DX_RIGHTDOWN, DX_RIGHT),
            turn(8, DX_LEFT, DX_LEFTUP),
            turn(9, DX_LEFTUP, DX_UP),
            turn(10, DX_LEFT, DX_LEFTDOWN),
            turn(11, DX_LEFTDOWN, DX_DOWN),
            turn(12, DX_RIGHT, DX_RIGHTUP),
            turn(13, DX_RIGHTUP, DX_UP),
            turn(14, DX_RIGHT, DX_RIGHTDOWN),
            turn(15, DX_RIGHTDOWN, DX_DOWN),
            act(0, DX_UP),
            act(1, DX_DOWN),
            act(2, DX_LEFT),
            act(3, DX_RIGHT),
    });
}();

inline constexpr int CHAR_STATUSES = CHAR_MOTIONS.back().last() + 1;

/* the motion a status belongs to; nullptr for a number that is none */
constexpr const CharMotion *char_motion(int status)
{
    constexpr auto by_status = [] {
        std::array<const CharMotion *, CHAR_STATUSES> at{};

        for (const CharMotion &m : CHAR_MOTIONS) {
            for (int s = m.first; s <= m.last(); s++) {
                at[(size_t)s] = &m;
            }
        }
        return at;
    }();

    return status >= 0 && status < CHAR_STATUSES ? by_status[(size_t)status] : nullptr;
}

#endif
