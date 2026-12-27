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
#include "world/art_library.h"
#include "world/map_data.h"

class SpriteNames {
  public:
    /* a character's look has the name the art library gives it */
    void build(const MapData &map, const ArtLibrary &art = {});
    void name(int sprite, const std::string &is);
    /* the name, or "" when nothing with a name uses the sprite */
    std::string of(int sprite) const;

  private:
    std::map<int, std::string> names;
};

/* The name of a sprite's picture, what everybody calls it: "items/potions/blue"; a character's is that of its folder.
   "none" for 0, and a number that has no picture says so. */
std::string sprite_name(const NumberedSprites &sprites, int nr);

/* the one list the panels share; main builds it after the content is loaded */
SpriteNames &sprite_names();

#endif
