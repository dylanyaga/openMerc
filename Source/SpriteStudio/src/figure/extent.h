/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* How far what is on a bone reaches from it. */
#ifndef FIGURES_EXTENT_H
#define FIGURES_EXTENT_H

#include <algorithm>
#include <optional>

#include "figure/figure.h"

/* pixels to the front and the back of the bone, away from the middle of him and towards it */
struct Extent {
    double front = 0, back = 0, out = 0, in = 0;

    /* half as thick as it is where it is thinnest */
    double thick() const
    {
        return std::min(front + back, out + in) / 2;
    }
    double area() const
    {
        return (front + back) * (out + in);
    }
};

inline constexpr double CLOTH_THICK = 0.6; /* pixels hanging cloth is off the legs under it */

/* 1 for a cross-section that is an ellipse, and the less the squarer it is */
inline double roundness(double square)
{
    return 1 - 0.85 * square / 100;
}
/* the same as the power its outline goes by: 2 is an ellipse */
inline double outline_power(double square)
{
    return 2 / roundness(square);
}
/* how far a place is on the way from the middle of a cross-section, which has some width there, to its outline: 1 is on it */
double share_of_way(const Ring &ring, double square, double front, double out);

/* of all parts on the bone of this side at this place (percent), but for hanging cloth; nullopt where there is none.
   On a bone he has one of, both sides are the same. `seen` is as as_seen() leaves it. */
std::optional<Extent> extent_at(const Figure &seen, Bone bone, Side side, double at);

/* of the one part that is the largest there: the skull or the hair on it, not the horns, the snout or the beard */
std::optional<Extent> largest_at(const Figure &seen, Bone bone, Side side, double at);

#endif
