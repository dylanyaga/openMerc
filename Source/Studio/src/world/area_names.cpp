/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/area_names.h"

#include <algorithm>
#include <iterator>
#include <vector>

int area_index_at(const std::vector<Area> &areas, int x, int y)
{
    int best = -1;
    long best_size = 0;

    for (int i = 0; i < (int)areas.size(); i++) {
        const Area &a = areas[(size_t)i];
        const long size = (long)(a.x2 - a.x1 + 1) * (a.y2 - a.y1 + 1);

        if (x >= a.x1 && x <= a.x2 && y >= a.y1 && y <= a.y2 && (best < 0 || size < best_size)) {
            best = i;
            best_size = size;
        }
    }
    return best;
}

std::string area_names_at(const std::vector<Area> &areas, int x, int y)
{
    std::vector<const Area *> in;

    for (const Area &a : areas) {
        if (x >= a.x1 && x <= a.x2 && y >= a.y1 && y <= a.y2) {
            in.push_back(&a);
        }
    }
    std::stable_sort(in.begin(), in.end(), [](const Area *a, const Area *b) {
        return (a->x2 - a->x1 + 1) * (a->y2 - a->y1 + 1) < (b->x2 - b->x1 + 1) * (b->y2 - b->y1 + 1);
    });
    std::string s;

    for (const Area *a : in) {
        if (!s.empty()) {
            s += ", ";
        }
        s += a->name;
    }
    return s;
}
