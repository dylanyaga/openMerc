/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/cut_out.h"

#include <algorithm>

CutOut cut_out(const Picture &picture, Cut cut)
{
    int top = 0;

    if (cut == Cut::All) {
        return cut_between(5, 2, 59, PICTURE_SIZE);
    }
    if (cut == Cut::Middle) {
        return cut_between(14, 0, 50, PICTURE_SIZE);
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
    return cut_between(18, top, 46, top + 32);
}
