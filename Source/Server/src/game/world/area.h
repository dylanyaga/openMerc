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

#include <string>
#include <vector>

#include "Common/area_data.h"

/* the map's named areas (game().areas): content, content/areas.toml -> world.db; a new world starts with the table
   in Common/areas.h */
class Areas {
  public:
    std::vector<Area> list = default_areas();

    /* every area the tile lies in, in the list's order (empty: none): "Aston, Temple" */
    std::string names_at(int x, int y) const
    {
        return describe(x, y, Telling::names);
    }
    /* the same as part of a sentence: "in Aston, in the Temple" */
    std::string where(int x, int y) const
    {
        return describe(x, y, Telling::sentence);
    }

    /* the tile lies in an area of this name */
    bool is_in(const std::string &name, int x, int y) const;

    bool operator==(const Areas &) const = default;

  private:
    enum class Telling {
        names,
        sentence
    };
    std::string describe(int x, int y, Telling how) const;
};

#endif
