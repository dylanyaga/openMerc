/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How the client animates pictures, as tables: which pictures after an object's or a character's first one are
   drawn when (mirrors Client/src/game/tile_animation.cpp; the frame numbers of a character are the server's,
   game/motions/motion.cpp). */
#ifndef STUDIO_ANIM_H
#define STUDIO_ANIM_H

#include <string>
#include <vector>

/* one way an object moves: the item's `status` value and how many pictures of its sprite's row it runs through */
struct ObjectAnim {
    const char *name;
    int status;
    int frames;
};

const std::vector<ObjectAnim> &object_anims();
/* the kind with this item status, else nullptr */
const ObjectAnim *object_anim(int status);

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

#endif
