/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Fur: tufts that lie downwards, strand beside strand around a part, and hang over its lower edge. */
#ifndef FIGURES_FUR_H
#define FIGURES_FUR_H

#include <cstddef>
#include <vector>

#include "figure/vec.h"

/* by how much its tufts change the light at a place of a part, in pixels round it and down: -1 to 1 */
double fur_mark(double round, double down);

/* the fur of one part: always the same at a place of it, so it moves with him */
class Pelt {
  public:
    /* `outline`: the corners of one of its cross-sections, in order around it, the first in front. The strands are as
       wide as they should be there; all the way down the part there are as many. */
    explicit Pelt(const std::vector<Vec3> &outline);

    /* pixels it stands off the skin at a corner, so far down the part; no more than it lies under it on average, so a
       furry part is as wide as its rings say */
    double height(size_t corner, double down) const;
    /* pixels it hangs over the lower edge at a corner: in teeth, long and short by turns, a long one behind him */
    double hangs(size_t corner) const;

  private:
    std::vector<double> strand; /* where each corner is, in strands from the front */
    std::vector<double> tooth;  /* and in teeth */
    double full = 1;            /* the share of its length the fur has: less on a thin part */
};

#endif
