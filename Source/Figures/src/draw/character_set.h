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

#include "draw/picture.h"

/* one picture of a set */
struct SetPicture {
    int offset; /* after the character's first number */
    Pose pose;
    double yaw; /* as Eye takes it */
};

/* the way a figure looks (Eye's yaw) that faces DX_* of the map */
double facing_yaw(int facing);

/* every picture the game has a use for, by offset (Common/char_motion.h) */
std::vector<SetPicture> set_pictures(const PoseSet &poses);

/* draws them all, on every core */
std::map<int, Picture> draw_set(const Figure &figure, const PoseSet &poses, const View &view = {});

/* Writes each picture as NNN.png, by its offset: what Studio's Art page reads as a character. A folder that has such
   pictures already is refused, unless `replace` is set. */
bool save_set(const std::map<int, Picture> &pictures, const std::string &folder, bool replace, std::string &err);

#endif
