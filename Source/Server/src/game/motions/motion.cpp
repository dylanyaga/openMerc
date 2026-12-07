/*
 * The motions by frame (game/motions/motion.h).
 */
#include <array>

#include "core/server.h"
#include "game/motions/motion.h"
#include "game/motions/walk/walk_motion.h"
#include "game/motions/turn/turn_motion.h"
#include "game/motions/misc/misc_motion.h"

namespace {

constexpr WalkMotion walk_up(16, 23, DX_UP, 0, -1);
constexpr WalkMotion walk_down(24, 31, DX_DOWN, 0, 1);
constexpr WalkMotion walk_left(32, 39, DX_LEFT, -1, 0);
constexpr WalkMotion walk_right(40, 47, DX_RIGHT, 1, 0);
constexpr WalkMotion walk_leftup(48, 59, DX_LEFTUP, -1, -1);
constexpr WalkMotion walk_leftdown(60, 71, DX_LEFTDOWN, -1, 1);
constexpr WalkMotion walk_rightup(72, 83, DX_RIGHTUP, 1, -1);
constexpr WalkMotion walk_rightdown(84, 95, DX_RIGHTDOWN, 1, 1);

/* each ends facing its direction; turns come in pairs (from either side) */
constexpr TurnMotion turn_96(96, 99, DX_LEFTUP);
constexpr TurnMotion turn_100(100, 103, DX_LEFT);
constexpr TurnMotion turn_104(104, 107, DX_RIGHTUP);
constexpr TurnMotion turn_108(108, 111, DX_RIGHT);
constexpr TurnMotion turn_112(112, 115, DX_LEFTDOWN);
constexpr TurnMotion turn_116(116, 119, DX_LEFT);
constexpr TurnMotion turn_120(120, 123, DX_RIGHTDOWN);
constexpr TurnMotion turn_124(124, 127, DX_RIGHT);
constexpr TurnMotion turn_128(128, 131, DX_LEFTUP);
constexpr TurnMotion turn_132(132, 135, DX_UP);
constexpr TurnMotion turn_136(136, 139, DX_LEFTDOWN);
constexpr TurnMotion turn_140(140, 143, DX_DOWN);
constexpr TurnMotion turn_144(144, 147, DX_RIGHTUP);
constexpr TurnMotion turn_148(148, 151, DX_UP);
constexpr TurnMotion turn_152(152, 155, DX_RIGHTDOWN);
constexpr TurnMotion turn_156(156, 159, DX_DOWN);

constexpr MiscMotion misc_up(160, 167);
constexpr MiscMotion misc_down(168, 175);
constexpr MiscMotion misc_left(176, 183);
constexpr MiscMotion misc_right(184, 191);

constexpr const WalkMotion *walks[] = {&walk_up,     &walk_down,     &walk_left,    &walk_right,
                                       &walk_leftup, &walk_leftdown, &walk_rightup, &walk_rightdown};

constexpr const Motion *motions[] = {
        &walk_up,        &walk_down, &walk_left, &walk_right, &walk_leftup, &walk_leftdown, &walk_rightup,
        &walk_rightdown, &turn_96,   &turn_100,  &turn_104,   &turn_108,    &turn_112,      &turn_116,
        &turn_120,       &turn_124,  &turn_128,  &turn_132,   &turn_136,    &turn_140,      &turn_144,
        &turn_148,       &turn_152,  &turn_156,  &misc_up,    &misc_down,   &misc_left,     &misc_right};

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
