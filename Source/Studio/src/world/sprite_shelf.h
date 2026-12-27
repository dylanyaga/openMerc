/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What the pickers of sprites offer: the pictures of one folder of Resources/Sprites, or those that have the words typed
   in their names. A character is never offered (world/looks.h has those), and a picture that is drawn by itself as part
   of another only on request, unless a tile or an item uses it: a lowered one, the later ones of an animation or of the
   stages of wear. */
#ifndef STUDIO_SPRITE_SHELF_H
#define STUDIO_SPRITE_SHELF_H

#include <set>
#include <span>
#include <string>
#include <vector>
#include "Common/sprite_numbers.h"
#include "world/map_data.h"
#include "world/sprite_names.h"

/* a folder, with all that lies below it */
struct ShelfFolder {
    std::string name; /* "items", "items/potions" */
    int pictures = 0;
};

class SpriteShelf {
  public:
    /* the top folders a picker offers, in the order of its menu */
    using Tops = std::span<const char *const>;

    /* which pictures the tiles, the items and their kinds use */
    void note_uses(const MapData &map);
    /* the sprites there are now; `called`: what things with a sprite are called, for the search */
    void read(const NumberedSprites &sprites, const SpriteNames &called);

    std::vector<ShelfFolder> folders(Tops tops, bool every) const;
    /* a folder's pictures, by name; "": those of all the tops */
    std::vector<int> in(Tops tops, const std::string &folder, bool every) const;
    /* Those with every word that was typed in their name or in what uses them: "blue potion". Upper case and _ do not
       matter. */
    std::vector<int> found(Tops tops, const std::string &typed, bool every) const;
    /* the folder a picture lies in; "": it is not here */
    std::string folder_of(int nr) const;

  private:
    struct Picture {
        int number;
        std::string folder;
        std::string text; /* what the search looks through */
        bool is_part;     /* offered on request only */
    };

    std::vector<Picture> pictures;
    std::set<int> used;
};

#endif
