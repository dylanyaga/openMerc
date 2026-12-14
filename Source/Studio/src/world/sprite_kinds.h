/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What each sprite is for. The sprite files hold everything the client draws: the interface (cursors, ranks, fonts,
   buttons), the characters' animation sheets and the sprites of the world (tiles, walls, decorations, items). The map
   editor offers only what a tile or an item uses; the item editor offers every sprite that is not an interface or a
   character sprite. */
#ifndef STUDIO_SPRITE_KINDS_H
#define STUDIO_SPRITE_KINDS_H

#include <vector>
#include "world/map_data.h"

enum class SpriteKind {
    Used,      /* a tile, a wall, a decoration or an item of the game uses it */
    Other,     /* a world sprite nothing uses yet */
    Interface, /* the client's interface: cursors, ranks, fonts, buttons */
    Character  /* an animation sheet of a character */
};

class SpriteKinds {
  public:
    /* works out the kinds from what the map, the items and the character templates use */
    void build(const MapData &map);
    SpriteKind of(int sprite) const;

    /* the given sprites (numbers with files) that have the kind(s) */
    std::vector<int> used(const std::vector<int> &all) const;
    std::vector<int> not_interface_or_character(const std::vector<int> &all) const;

  private:
    std::vector<unsigned char> kind; /* by sprite number */
};

#endif
