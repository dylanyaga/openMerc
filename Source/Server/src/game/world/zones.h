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
 * The weather zones: what each zone number painted on the map (struct map's
 * zone, 0 = none) stands for (game().zones). They are content: the TOML files in
 * content/zones/ (storage/content.cpp), loaded into world.db's zones table
 * (storage/db/zones_db.h), from there into this at start-up.
 *
 * `fog` is how thick the fog normally lies over the zone, in percent (0 =
 * none, 100 = the thickest the client draws).
 */
#ifndef OPENMERC_ZONES_H
#define OPENMERC_ZONES_H

#include <string>
#include <vector>

struct Zone {
    int id = 0; /* 1..65535, the number painted on the map */
    std::string name;
    int fog = 0; /* 0..100 */

    bool operator==(const Zone &) const = default;
};

class Zones {
  public:
    std::vector<Zone> list; /* by id */

    /* the zone with this number, or nullptr (a number painted on the map may have no row) */
    const Zone *find(int id) const
    {
        for (const Zone &z : list) {
            if (z.id == id) {
                return &z;
            }
        }
        return nullptr;
    }

    bool operator==(const Zones &) const = default;
};

#endif
