/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What is missing of a torn part: its loose end hangs in tongues, and it has holes. */
#ifndef FIGURES_TATTERS_H
#define FIGURES_TATTERS_H

#include <cstdint>
#include <vector>

#include "figure/figure.h"

/* always the same for a name and a side, so it does not flicker while he moves */
class Tatters {
  public:
    Tatters(const Part &part, Side side, double bone_length);

    /* at this share of the way around it, and this place on the bone */
    bool gone(double around, double at) const;

  private:
    struct Hole {
        double around, up, wide, high; /* share of the way around; the others in pixels */
    };

    double thrown(double least, double most); /* the next number of the dice */

    double length;
    bool loose;
    double low, girth = 0; /* the place of its lower end on the bone; pixels around it */
    uint32_t dice;
    std::vector<double> edge; /* how far up it is torn, in pixels, at even steps around */
    std::vector<Hole> holes;
};

#endif
