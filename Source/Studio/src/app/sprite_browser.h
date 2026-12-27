/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The way to a sprite, the same for the brush and for an item's picture: a box to search in, a menu of the folders, and
   the pictures below them. */
#ifndef STUDIO_SPRITE_BROWSER_H
#define STUDIO_SPRITE_BROWSER_H

#include <functional>
#include <string>
#include <vector>
#include "gfx/sprite_store.h"
#include "world/sprite_shelf.h"

/* what is typed and chosen */
struct SpriteBrowse {
    static constexpr const char *OWN = "*"; /* the folder that stands for the picker's own list */

    char typed[64] = {};
    std::string folder; /* "": all */
    bool every = false; /* the later pictures of an animation too */

    /* shows the folder of a picture, for one that is not in sight */
    void go_to(const SpriteShelf &shelf, int nr);
};

/* a list of the picker's own, the first choice in the menu */
struct OwnSprites {
    const char *name;
    const std::vector<int> &sprites;
};

/* The box, the menu and what else narrows the pictures; the ones to show. What is typed is looked for in all folders. */
std::vector<int> browse_sprites(SpriteBrowse &ui, const SpriteShelf &shelf, SpriteShelf::Tops tops,
                                const OwnSprites *own = nullptr);

/* The pictures in a child that scrolls; the number of the one that was clicked, 0: none. `scroll_to`: one to bring into
   sight, 0 afterwards. `with_cell` is called after each cell: for a mark on it and rows of its menu. */
int sprite_pictures(SpriteStore &store, const std::vector<int> &list, int current, int *scroll_to,
                    const std::function<void(int)> &with_cell = {});

/* the right button's menu on the cell before it: the name, a row to copy it, and the caller's rows */
void sprite_menu(const SpriteStore &store, int nr, const std::function<void()> &rows = {});

#endif
