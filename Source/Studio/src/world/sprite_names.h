/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What each sprite is called: the first item template, character template or placed item that uses it. */
#ifndef STUDIO_SPRITE_NAMES_H
#define STUDIO_SPRITE_NAMES_H

#include <map>
#include <string>
#include "world/map_data.h"

class SpriteNames {
  public:
    void build(const MapData &map);
    /* the name, or "" when nothing with a name uses the sprite */
    std::string of(int sprite) const;

  private:
    std::map<int, std::string> names;
};

/* the one list the panels share; main builds it after the content is loaded */
SpriteNames &sprite_names();

#endif
