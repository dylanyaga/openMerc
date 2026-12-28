/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What uses each sprite: tiles, items, NPCs, a table of the content, other sprites, and the code of the game. One that has
   no use can be removed. */
#ifndef STUDIO_SPRITE_USES_H
#define STUDIO_SPRITE_USES_H

#include <map>
#include <string>
#include <vector>
#include "Common/sprite_numbers.h"
#include "world/map_data.h"

/* the code of the server or the client shows it by its name: it keeps that name, and stays */
bool drawn_by_the_game(const std::string &sprite);

class SpriteUses {
  public:
    /* goes over the whole map */
    void count(const MapData &map, const NumberedSprites &sprites);
    /* a line for each kind of use; none: no known use */
    const std::vector<std::string> &of(const std::string &sprite) const;

  private:
    std::map<std::string, std::vector<std::string>> lines; /* by the sprite's name */
};

#endif
