/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How much two characters look alike, picture by picture: a figure's own against those of the game. */
#ifndef FIGURES_COMPARE_H
#define FIGURES_COMPARE_H

#include <string>

#include "draw/character_set.h"

/* of one pair of pictures, or of several added up */
struct Likeness {
    int shared = 0;   /* pixels solid in both */
    int either = 0;   /* solid in at least one */
    double apart = 0; /* how far the shared pixels' colours are apart, each from 0 to 1 (black and white) */

    /* 1: the same outline */
    double overlap() const
    {
        return either ? (double)shared / either : 1;
    }
    /* the mean of the shared pixels */
    double colour() const
    {
        return shared ? apart / shared : 0;
    }
    Likeness &operator+=(const Likeness &o)
    {
        shared += o.shared;
        either += o.either;
        apart += o.apart;
        return *this;
    }
};

Likeness compare(const Picture &a, const Picture &b);

/* One number for a search, 1 for equal pictures: a pixel only one of them has counts as nothing, a shared one the less
   the farther its colours are apart. */
double resemblance(const Picture &a, const Picture &b);

/* the pictures of the game's character `sprite` (characters/templar_m); those of another size are left out. False with
   err when there are none. */
bool load_original(const std::string &graphics, const std::string &sprite, PictureSet &out, std::string &err);

/* a line for each motion both have, and one for all of them: overlap, the lowest overlap, colour */
std::string comparison(const PictureSet &original, const PictureSet &copy);
/* writes the pictures of one motion, enlarged: each row of originals above the row of copies */
bool save_sheet(const PictureSet &original, const PictureSet &copy, const std::string &motion, const std::string &path,
                std::string &err);

#endif
