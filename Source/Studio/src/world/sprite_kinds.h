/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What each sprite is for. The sprite files hold everything the client draws: the characters' animation sheets, the
   sprites of the world (tiles, walls, decorations, items) and the rest, which is the interface (cursors, ranks, fonts,
   buttons, and pictures nothing uses). A sprite is Used when a tile, an item or an item template uses it (whatever its
   number), a Character when it lies in the 1024 numbers after a character template's base sprite, Spare when it is in
   the numbers kept for sprites made later (FIRST_NEW_SPRITE to ITEM_SPRITE_MAX) and nothing uses it yet, and an
   Interface otherwise. The map editor offers what is Used; the item editor Used and Spare, or on request every sprite
   but the characters'. */
#ifndef STUDIO_SPRITE_KINDS_H
#define STUDIO_SPRITE_KINDS_H

#include <vector>
#include "world/art_library.h"
#include "world/map_data.h"

enum class SpriteKind {
    Used,      /* a tile, a wall, a decoration or an item of the game uses it */
    Spare,     /* in the numbers kept for new sprites, and nothing uses it yet */
    Interface, /* everything else: cursors, ranks, fonts, buttons, pictures nothing uses */
    Character  /* an animation sheet of a character */
};

class SpriteKinds {
  public:
    /* works out the kinds from what the map, the items and the character templates use */
    void build(const MapData &map, const ArtLibrary *art = nullptr);
    SpriteKind of(int sprite) const;

    /* the given sprites (numbers with files) that have the kind(s) */
    std::vector<int> used(const std::vector<int> &all) const;
    /* Used and Spare: what a new item may look like */
    std::vector<int> usable(const std::vector<int> &all) const;
    /* only the Spare ones: the numbers kept for sprites made later that nothing uses yet */
    std::vector<int> spare(const std::vector<int> &all) const;
    /* everything but the characters' sheets */
    std::vector<int> not_character(const std::vector<int> &all) const;

  private:
    std::vector<unsigned char> kind; /* by sprite number */
};

#endif
