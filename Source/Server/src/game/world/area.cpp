/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/server.h"
#include "game/world/area.h"

std::string Areas::describe(int x, int y, Telling how) const
{
    static const char *const before[AREA_HOWS] = {"in ", "in the ", "on ", "at "};
    std::string text;

    for (const Area &a : list) {
        if (x < a.x1 || y < a.y1 || x > a.x2 || y > a.y2) {
            continue;
        }
        if (!text.empty()) {
            text += ", ";
        }
        if (how == Telling::sentence) {
            text += before[a.flag >= 0 && a.flag < AREA_HOWS ? a.flag : 0];
        }
        text += a.name;
    }
    return text;
}

bool Areas::is_in(const std::string &name, int x, int y) const
{
    for (const Area &a : list) {
        if (a.name == name && x >= a.x1 && y >= a.y1 && x <= a.x2 && y <= a.y2) {
            return true;
        }
    }
    return false;
}
