/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the reader and the writer of figure files have in common. */
#ifndef FIGURES_TEXT_FORMAT_H
#define FIGURES_TEXT_FORMAT_H

#include <cmath>
#include <string>

/* The words a part may have before its rings, besides HANG_NAMES: it lies on one side only; it is the edge of a weapon;
   and after "open", its lower edge runs down to a point. */
inline constexpr const char *PLATE = "plate", *EDGE = "edge", *POINTED = "pointed";

inline std::string tenths(double v)
{
    return std::to_string(std::lround(v * 10));
}

#endif
