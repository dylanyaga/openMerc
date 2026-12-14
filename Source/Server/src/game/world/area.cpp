/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

#include "core/server.h"
#include "game/world/area.h"

// return a description of the area character cn is in
char *Character::area_name(int verbose) const
{
    Character cn = *this;
    int n, flag = 0;
    static char buf[512];

    buf[0] = 0;

    if (cn.nr() < 1 || cn.nr() >= MAXCHARS) {
        return buf;
    }

    const std::vector<Area> &areas = game().areas.list;

    for (n = 0; n < (int)areas.size(); n++) {
        if (cn->x >= areas[n].x1 && cn->y >= areas[n].y1 && cn->x <= areas[n].x2 && cn->y <= areas[n].y2) {
            if (verbose) {
                if (!flag) {
                    strcat(buf, "In ");
                    flag = 1;
                } else {
                    strcat(buf, ", in ");
                }
                if (areas[n].flag == 1) {
                    strcat(buf, "the ");
                } else if (areas[n].flag == 2) {
                    strcat(buf, "on ");
                } else if (areas[n].flag == 3) {
                    strcat(buf, "at ");
                }
                strcat(buf, areas[n].name.c_str());
            } else {
                if (!flag) {
                    flag = 1;
                } else {
                    strcat(buf, ", ");
                }
                strcat(buf, areas[n].name.c_str());
            }
        }
    }

    return buf;
}

//return the area description for x,y
char *get_area_m(int x, int y, int verbose)
{
    int n, flag = 0;
    static char buf[512];

    buf[0] = 0;

    const std::vector<Area> &areas = game().areas.list;

    for (n = 0; n < (int)areas.size(); n++) {
        if (x >= areas[n].x1 && y >= areas[n].y1 && x <= areas[n].x2 && y <= areas[n].y2) {
            if (verbose) {
                if (!flag) {
                    strcat(buf, "in ");
                    flag = 1;
                } else {
                    strcat(buf, ", in ");
                }
                if (areas[n].flag == 1) {
                    strcat(buf, "the ");
                } else if (areas[n].flag == 2) {
                    strcat(buf, "on ");
                } else if (areas[n].flag == 3) {
                    strcat(buf, "at ");
                }
                strcat(buf, areas[n].name.c_str());
            } else {
                if (!flag) {
                    flag = 1;
                } else {
                    strcat(buf, ", ");
                }
                strcat(buf, areas[n].name.c_str());
            }
        }
    }

    return buf;
}
