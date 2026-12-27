/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The outline of a part: how wide it is anywhere along its bone, and what shape a cross-section has. */
#ifndef FIGURES_OUTLINE_H
#define FIGURES_OUTLINE_H

#include <optional>
#include <vector>

#include "figure/figure.h"

/* The outline between the rings: a smooth line through all of them that never goes beyond the two it is between, so a
   part is nowhere wider than its rings say. `at` is brought to the rings' range. */
Ring outline_at(const std::vector<Ring> &rings, double at);
/* the same of a part with its round ends, on a bone so many pixels long; nullopt beyond them */
std::optional<Ring> whole_outline_at(const Part &part, double at, double length);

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

#endif
