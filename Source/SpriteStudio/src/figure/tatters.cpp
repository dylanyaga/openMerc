/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/tatters.h"

#include <algorithm>
#include <cmath>

Tatters::Tatters(const Part &part, Side side, double bone_length)
    : length(bone_length), loose(part.loose), low(is_paired(part.bone) ? part.rings.back().at : part.rings.front().at),
      dice(2166136261u + (uint32_t)side)
{
    for (const char c : part.name) {
        dice = (dice ^ (uint8_t)c) * 16777619u;
    }
    const double long_is = (part.rings.back().at - part.rings.front().at) / 100 * length, share = part.torn / 100;
    double wide = 0;

    for (const Ring &r : part.rings) {
        wide = std::max(wide, r.girth());
    }
    girth = std::max(wide, 1.0);

    const int tongues = std::max(2, (int)std::lround(girth / 5));

    for (int i = 0; i < tongues; i++) { /* deep and shallow by turns */
        edge.push_back(long_is * share * between(0.55, 1));
        edge.push_back(long_is * share * between(0, 0.3));
    }
    const auto count = (int)std::lround(share * long_is * girth / 32);

    for (int i = 0; i < count; i++) {
        holes.push_back({between(0, 1), long_is * between(0.1, 0.92), between(0.8, 1.4) * (1 + share),
                         between(1.1, 2.2) * (1 + share)});
    }
}

bool Tatters::gone(double around, double at) const
{
    const double up = std::abs(at - low) / 100 * length, on = around * (double)edge.size();
    const size_t i = (size_t)on % edge.size();

    if (loose && up < std::lerp(edge[i], edge[(i + 1) % edge.size()], on - std::floor(on))) {
        return true;
    }
    return std::ranges::any_of(holes, [&](const Hole &h) {
        const double away = std::remainder(around - h.around, 1) * girth;

        return std::hypot(away / h.wide, (up - h.up) / h.high) < 1;
    });
}

double Tatters::between(double least, double most)
{
    dice = dice * 1664525u + 1013904223u;
    return least + (most - least) * (double)(dice >> 16) / 65536;
}
