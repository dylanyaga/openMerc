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
 * What always holds in the world between two ticks, whoever did what: each
 * thing is in one place, tiles and characters agree, ... The functions look
 * at the whole world and say in words what is broken; empty = all is well.
 */
#ifndef OPENMERC_TESTS_WORLD_RULES_H
#define OPENMERC_TESTS_WORLD_RULES_H

#include <string>
#include <vector>

/* each item in use is in exactly one place (a tile, a slot, a hand) and says so itself */
std::vector<std::string> broken_places();
/* a tile names who stands on it and who comes, and they name the tile; a body is on a tile, in a grave or on its way */
std::vector<std::string> broken_tiles();
/* a character's values are what working them out again gives, unless that is about to happen (CF_UPDATE) */
std::vector<std::string> broken_values();
/* hitpoints, gold, experience are within their bounds; what is worn fits its slot */
std::vector<std::string> broken_bounds();
/* companion and master, connection and player, grave and body name each other */
std::vector<std::string> broken_links();
/* all of the above, one after another; not whole_map = only the tiles that somebody or something says to be on, which
   takes a fraction of the time: a tile that names somebody who is elsewhere is then not seen */
std::vector<std::string> broken_rules(bool whole_map = true);

/* the map's light is what the lamps and characters on it give. Slow in a large world: every light is put down again */
std::vector<std::string> broken_light();

/* While one lives, what the server writes into its log */
class LogWatch {
  public:
    LogWatch();
    ~LogWatch();
    LogWatch(const LogWatch &) = delete;
    LogWatch &operator=(const LogWatch &) = delete;

    /* the lines since the last call */
    std::vector<std::string> lines();
};

/* those of the lines with which the server says that it found its world broken (and put it right) */
std::vector<std::string> repairs(std::vector<std::string> lines);

#endif
