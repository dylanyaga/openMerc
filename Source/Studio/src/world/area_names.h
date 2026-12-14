/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The named areas of the map (Common/areas.h, the table the server tells players their place from). */
#ifndef STUDIO_AREA_NAMES_H
#define STUDIO_AREA_NAMES_H

#include <string>
#include <vector>
#include "Common/area_data.h"

/* the names of every area that holds tile (x, y), smallest first: "Temple of Skua, Aston" ("" when none) */
std::string area_names_at(const std::vector<Area> &areas, int x, int y);

/* the index of the smallest area that holds tile (x, y), or -1 */
int area_index_at(const std::vector<Area> &areas, int x, int y);

#endif
