/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a figure wears: put on, taken off, and what is seen of it. */
#include "app/cut_out.h"

#include <algorithm>

std::pair<ImVec2, ImVec2> cut_out(const Picture &picture, Cut cut)
{
    int top = 0;

    if (cut == Cut::All) {
        return {ImVec2(5 / 64.f, 2 / 64.f), ImVec2(59 / 64.f, 1)};
    }
    if (cut == Cut::Middle) {
        return {ImVec2(14 / 64.f, 0), ImVec2(50 / 64.f, 1)};
    }
    const auto empty = [&picture](int y) {
        for (int x = 24; x < 40; x++) {
            if (picture.solid(x, y)) {
                return false;
            }
        }
        return true;
    };

    while (top < PICTURE_SIZE - 34 && empty(top)) {
        top++;
    }
    top = std::max(0, cut == Cut::Head ? top - 2 : top + 3);
    return {ImVec2(18 / 64.f, (float)top / 64), ImVec2(46 / 64.f, (float)(top + 32) / 64)};
}
