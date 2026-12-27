/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "figure/fur.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {

constexpr double WIDE = 1.7, WIDE_MARK = 1.3;  /* pixels: a strand; and as the light shows it */
constexpr double LONG = 8;                     /* pixels from one tuft of a strand to its next, on average */
constexpr double LEAST_HIGH = 0.5, HIGH = 2.6; /* pixels the tip of a tuft stands off: the least and the most */
constexpr double MIDDLE_HIGH = 0.4;            /* pixels: so high all of it is on average */
constexpr double TOOTH = 2.2;                  /* pixels: a narrower one would not be seen */
constexpr double HANGS = 5.5, CUT = 1.5;       /* pixels the longest tooth has, and how far up they begin */
constexpr double THIN = 8;                     /* pixels: a part that is less wide has shorter fur */
constexpr double ROOT = 0.25;                  /* the share of a tuft that is in the shadow of the one above it */

struct Tuft {
    double along;  /* 0 at its root, 1 at its tip */
    double across; /* 0 in its middle, 1 at its sides */
    double size;   /* 0 to 1 */
    double shade;  /* -1 to 1 */
};

/* 0 to 1, always the same for these two */
double chance(int a, int b)
{
    uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ 0x9e3779b9u;

    h = (h ^ (h >> 13)) * 1274126177u;
    h = (h ^ (h >> 16)) * 2246822519u;
    return ((h ^ (h >> 13)) & 0xffff) / 65536.0;
}

/* 0 in the middle of a strand or tooth, 1 at its sides */
double aside(double at)
{
    return std::abs(2 * (at - std::floor(at)) - 1);
}

Tuft tuft_at(double strand, double down)
{
    const int column = (int)std::floor(strand);
    /* no two strands have their tufts at one height, or of one length: that would be a band around him */
    const double at = down / LONG * (0.8 + 0.4 * chance(column, 1)) + chance(column, 2);
    const int row = (int)std::floor(at);

    return {at - row, aside(strand), chance(column, row * 7 + 3), 2 * chance(column, row * 7 + 5) - 1};
}

} // namespace

double fur_mark(double round, double down)
{
    const Tuft t = tuft_at(round / WIDE_MARK, down);

    return 0.3 * t.shade - (t.along < ROOT ? 0.4 : 0);
}

Pelt::Pelt(const std::vector<Vec3> &outline)
{
    double round = 0, wide = 0;

    for (size_t k = 0; k < outline.size(); k++) {
        strand.push_back(round);
        round += length(outline[(k + 1) % outline.size()] - outline[k]);
        wide = std::max(wide, length(outline[(k + outline.size() / 2) % outline.size()] - outline[k]));
    }
    full = std::min(1.0, wide / THIN);
    const double strands = std::max(3.0, std::round(round / WIDE));
    /* A long and a short one by turns. Behind him and before him a long one has its middle, so on a flat strip those of
       its two sides hang one before the other and do not fill each other's gaps. */
    const int teeth = 4 * std::max(1, (int)std::lround(round / (4 * TOOTH)));

    for (double &s : strand) {
        const double share = round > 0 ? s / round : 0;

        s = share * strands;
        tooth.push_back(std::fmod(share * teeth + 1.5, teeth)); /* the odd ones are long */
    }
}

double Pelt::height(size_t corner, double down) const
{
    const Tuft t = tuft_at(strand[corner], down);
    const double tip = std::lerp(LEAST_HIGH, HIGH, t.size * t.size * t.size); /* few are large */

    return full * (tip * t.along * (1 - 0.6 * t.across * t.across) - MIDDLE_HIGH);
}

double Pelt::hangs(size_t corner) const
{
    const double at = tooth[corner], side = aside(at);
    const int number = (int)std::floor(at);
    const double size = chance(number, 11), share = number % 2 ? 0.55 + 0.45 * size : 0.25 * size;

    return full * (HANGS * share * (1 - side * side) - CUT);
}
