/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* All pictures of a character: which pose, seen from where, the game shows at which number. */
#ifndef FIGURES_CHARACTER_SET_H
#define FIGURES_CHARACTER_SET_H

#include <map>
#include <string>
#include <vector>

#include "Common/character_codes.h"
#include "draw/picture.h"

/* one picture of a set */
struct SetPicture {
    int offset; /* after the character's first number */
    Pose pose;
    double yaw;         /* as Eye takes it */
    const char *motion; /* "stand", "walk", "turn", one of ACTION_NAMES or IN_CHAINS */
    int frame;          /* of the motion, from 0 */
};

/* the way a figure looks (Eye's yaw) that faces DX_* of the map */
double facing_yaw(int facing);

/* every picture the game has a use for, by offset (Common/char_motion.h) */
std::vector<SetPicture> set_pictures(const PoseSet &poses);

/* Somebody in chains is no motion of the game but a picture of a thing that stands there. He hangs on one of the two walls
   a player sees somebody on, so he is seen from two sides; their numbers here go on after the set's. */
inline constexpr int CHAINED_FACINGS[] = {DX_RIGHT, DX_UP};
inline constexpr int FIRST_CHAINED = 448;
/* those pictures; none if his poses have no such one */
std::vector<SetPicture> chained_pictures(const PoseSet &poses);

/* a character's pictures by offset */
using PictureSet = std::map<int, Picture>;

/* These pictures of set_pictures(poses) or chained_pictures(poses), on so many threads. What a pose makes of the figure is
   worked out once, however many of them show it: most are of one that others see from another side. */
std::vector<Picture> draw_pictures(const Figure &figure, const PoseSet &poses,
                                   const std::vector<const SetPicture *> &wanted, const View &view, unsigned threads);

/* draws them all, on every core */
PictureSet draw_set(const Figure &figure, const PoseSet &poses, const View &view = {});
/* the same of chained_pictures() */
PictureSet draw_chained(const Figure &figure, const PoseSet &poses);

/* Writes each picture as NNN.png, by its offset: what Studio's Art page reads as a character. A folder that has such
   pictures already is refused, unless `replace` is set. */
bool save_set(const PictureSet &pictures, const std::string &folder, bool replace, std::string &err);

#endif
