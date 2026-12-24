/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/anim.h"
#include "Common/char_motion.h"
#include "Common/item_motion.h"

#include <algorithm>

namespace {

/* an item's motion, by its first status */
ObjectAnim motion(const char *name, int status)
{
    const ItemMotion &m = *item_motion(status);

    return {name, status, m.pictures, m.apart};
}

const std::vector<ObjectAnim> ANIMS = {
        motion("Still", 0),     motion("2 frames", 6), motion("4 frames, each with a lowered picture", 2),
        motion("5 frames", 16), motion("8 frames", 8), motion("64 frames", 21),
};

std::vector<FrameRun> make_runs()
{
    /* as they look on screen, by DX_* (the map's "up" goes down and to the left) */
    static const char *const FACING[] = {"",     "down-right", "up-left", "down-left", "up-right",
                                         "left", "up",         "down",    "right"};
    /* by the client's action_group: the kinds of action */
    static const char *const ACTIONS[8] = {
            "attack", "pick up or drop", "surround attack", "other attack", "bow", "wave", "give or use", "skill"};
    std::vector<FrameRun> out;

    for (const CharMotion &m : CHAR_MOTIONS) {
        const std::string to = FACING[m.to];

        if (m.kind == CharMotion::Kind::Stand) {
            out.push_back({"stand", to, m.picture, m.pictures});
        } else if (m.kind == CharMotion::Kind::Walk) {
            out.push_back({"walk", to, m.picture, m.pictures});
        } else if (m.kind == CharMotion::Kind::Turn) {
            out.push_back({"turn", FACING[m.from] + (" to " + to), m.picture, m.pictures});
        }
    }
    for (int a = 0; a < 8; a++) {
        for (const CharMotion &m : CHAR_MOTIONS) {
            if (m.kind == CharMotion::Kind::Act) {
                out.push_back({ACTIONS[a], FACING[m.to], m.picture + a * ACT_PICTURES, m.pictures});
            }
        }
    }
    return out;
}

std::vector<int> make_offsets()
{
    std::vector<int> out;

    for (const FrameRun &r : character_runs()) {
        for (int i = 0; i < r.count; i++) {
            out.push_back(r.offset + i);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace

const std::vector<ObjectAnim> &object_anims()
{
    return ANIMS;
}

const ObjectAnim *object_anim(int status)
{
    for (const ObjectAnim &a : ANIMS) {
        if (a.status == status) {
            return &a;
        }
    }
    return nullptr;
}

int anim_numbers(const ObjectAnim &a)
{
    return a.frames * a.step;
}

const std::vector<FrameRun> &character_runs()
{
    static const std::vector<FrameRun> runs = make_runs();

    return runs;
}

std::string offset_name(int offset)
{
    for (const FrameRun &r : character_runs()) {
        if (offset >= r.offset && offset < r.offset + r.count) {
            return std::string(r.action) + " " + r.direction +
                   (r.count > 1 ? ", frame " + std::to_string(offset - r.offset + 1) : std::string()) + " (" +
                   std::to_string(offset) + ")";
        }
    }
    return std::to_string(offset);
}

const std::vector<int> &character_offsets()
{
    static const std::vector<int> offsets = make_offsets();

    return offsets;
}
