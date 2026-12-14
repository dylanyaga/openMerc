/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The map's named areas as content holds them (Server/content/areas.toml): a rectangle of tiles each, what a
   character is told about where it is and what Studio draws on the map. Areas may overlap; their order is the order
   they are told in. Shared by the server (game().areas) and Studio; area_text.h reads and writes the file. */
#pragma once

#include <string>
#include <vector>

struct Area {
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0; /* the corners, both inside */
    std::string name;
    int flag = 0; /* how it is told: 0 "in Aston", 1 "in the Temple", 2 "on Temple Street", 3 "at the Gate" */

    bool operator==(const Area &) const = default;
};

constexpr int AREA_HOWS = 4;
constexpr size_t AREA_NAME_MAX = 79;

/* the areas a new world starts with (the table in areas.h) */
std::vector<Area> default_areas();
