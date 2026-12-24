/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How the client animates pictures, as tables: which numbers after an object's or a character's first picture are
   drawn when (mirrors Client/src/game/tile_animation.cpp; the frame numbers of a character are the server's,
   game/motions/motion.cpp). */
#ifndef STUDIO_ANIM_H
#define STUDIO_ANIM_H

#include <string>
#include <vector>

/* one way an object moves: the item's `status` value, its frames and the step between their picture numbers */
struct ObjectAnim {
    const char *name;
    int status;
    int frames;
    int step; /* 2: the number after each frame is its lowered picture, drawn when walls are hidden */
};

const std::vector<ObjectAnim> &object_anims();
/* the kind with this item status, else nullptr */
const ObjectAnim *object_anim(int status);
/* how many picture numbers the animation holds */
int anim_numbers(const ObjectAnim &a);

/* a run of a character's pictures: an action seen in one direction */
struct FrameRun {
    const char *action;
    std::string direction;
    int offset; /* after the character's first picture number */
    int count;
};

/* every run; standing is one picture each */
const std::vector<FrameRun> &character_runs();
/* every offset a complete character has a picture at, ascending */
const std::vector<int> &character_offsets();
/* "walk down-left, frame 3 (66)" */
std::string offset_name(int offset);
/* a character holds this many numbers from its first (the game's rule, world/sprite_kinds.cpp) */
constexpr int CHARACTER_BLOCK = 1024;

#endif
