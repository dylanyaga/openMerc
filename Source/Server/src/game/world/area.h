/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The names of the map's areas (area.cpp).
 */
#ifndef OPENMERC_AREA_H
#define OPENMERC_AREA_H

#include <vector>

#include "Common/area_data.h"

/* the map's named areas (game().areas): content, content/areas.toml -> world.db; a new world starts with the table
   in Common/areas.h */
class Areas {
  public:
    std::vector<Area> list = default_areas();

    bool operator==(const Areas &) const = default;
};

char *get_area_m(int x, int y, int verbose);

#endif
