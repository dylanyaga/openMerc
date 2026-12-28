/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The sprites as textures, loaded when first drawn. */
#ifndef STUDIO_SPRITE_STORE_H
#define STUDIO_SPRITE_STORE_H

#include <SDL3/SDL.h>
#include <cstdint>
#include <deque>
#include <vector>
#include "gfx/sprite_files.h"

struct Sprite {
    SDL_Texture *texture = nullptr;
    int w = 0, h = 0;
    bool tried = false;
    std::vector<uint8_t> alpha; /* w * h bytes: the picture's opacity, for telling what the cursor points at */

    /* whether pixel (x, y) of the picture is (mostly) opaque; false outside it */
    bool opaque_at(int x, int y) const
    {
        return x >= 0 && y >= 0 && x < w && y < h && alpha[(size_t)y * (size_t)w + (size_t)x] > 40;
    }
};

class SpriteStore {
  public:
    SpriteStore(SDL_Renderer *r, const SpriteFiles &f) : renderer(r), files(f)
    {}
    ~SpriteStore();
    /* nullptr for a sprite with no file */
    const Sprite *get(int nr);
    /* forgets what was loaded for sprite nr (its file changed or appeared) */
    void forget(int nr);
    /* what they are */
    const NumberedSprites &known() const
    {
        return files.sprites();
    }

  private:
    SDL_Renderer *renderer;
    const SpriteFiles &files;
    std::deque<Sprite> sprites; /* by number (a deque: those that were given out stay where they are) */
};

#endif
