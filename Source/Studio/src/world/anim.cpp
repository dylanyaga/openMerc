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

#include <algorithm>

namespace {

const std::vector<ObjectAnim> ANIMS = {
        {"Still", 0, 1, 1},     {"2 frames", 6, 2, 1}, {"4 frames, each with a lowered picture", 2, 4, 2},
        {"5 frames", 16, 5, 1}, {"8 frames", 8, 8, 1}, {"64 frames", 21, 64, 1},
};

std::vector<FrameRun> make_runs()
{
    static const char *const EIGHT[8] = {"up",      "down",      "left",     "right",
                                         "up left", "down left", "up right", "down right"};
    static const char *const TURNS[16] = {
            "up to up left",     "up left to left",   "up to up right",      "up right to right",
            "down to down left", "down left to left", "down to down right",  "down right to right",
            "left to up left",   "up left to up",     "left to down left",   "down left to down",
            "right to up right", "up right to up",    "right to down right", "down right to down"};
    /* by the client's stattab: the kinds of action */
    static const char *const ACTIONS[8] = {
            "attack", "pick up or drop", "surround attack", "other attack", "bow", "wave", "give or use", "skill"};
    std::vector<FrameRun> out;

    for (int d = 0; d < 8; d++) {
        out.push_back({"stand", EIGHT[d], d * 8, 1});
    }
    for (int d = 0; d < 8; d++) {
        out.push_back({"walk", EIGHT[d], 64 + d * 8, 8});
    }
    for (int t = 0; t < 16; t++) {
        out.push_back({"turn", TURNS[t], 128 + t * 4, 4});
    }
    for (int a = 0; a < 8; a++) {
        for (int d = 0; d < 4; d++) {
            out.push_back({ACTIONS[a], EIGHT[d], 192 + a * 32 + d * 8, 8});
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

const std::vector<int> &character_offsets()
{
    static const std::vector<int> offsets = make_offsets();

    return offsets;
}
