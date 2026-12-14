/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/sprite_store.h"

SpriteStore::~SpriteStore()
{
    for (Sprite &s : sprites) {
        if (s.texture) {
            SDL_DestroyTexture(s.texture);
        }
    }
}

void SpriteStore::forget(int nr)
{
    if (nr > 0 && nr < MAX_SPRITE) {
        Sprite &s = sprites[(size_t)nr];

        if (s.texture) {
            SDL_DestroyTexture(s.texture);
        }
        s = Sprite();
    }
}

const Sprite *SpriteStore::get(int nr)
{
    if (nr <= 0 || nr >= MAX_SPRITE) {
        return nullptr;
    }
    Sprite &s = sprites[(size_t)nr];

    if (!s.tried) {
        s.tried = true;
        const std::string p = files.path(nr);

        if (!p.empty()) {
            SDL_Surface *surf = SDL_LoadPNG(p.c_str());

            if (surf) {
                s.texture = SDL_CreateTextureFromSurface(renderer, surf);
                s.w = surf->w;
                s.h = surf->h;
                SDL_DestroySurface(surf);
            }
        }
    }
    return s.texture ? &s : nullptr;
}
