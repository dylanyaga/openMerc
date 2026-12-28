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
    if (nr > 0 && (size_t)nr < sprites.size()) {
        Sprite &s = sprites[(size_t)nr];

        if (s.texture) {
            SDL_DestroyTexture(s.texture);
        }
        s = Sprite();
    }
}

const Sprite *SpriteStore::get(int nr)
{
    if (nr <= 0 || nr >= files.sprites().end()) {
        return nullptr;
    }
    if ((size_t)nr >= sprites.size()) {
        sprites.resize((size_t)files.sprites().end());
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
                if (SDL_Surface *rgba = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32)) {
                    s.alpha.resize((size_t)s.w * (size_t)s.h);
                    for (int y = 0; y < s.h; y++) {
                        const uint8_t *row = (const uint8_t *)rgba->pixels + (size_t)y * (size_t)rgba->pitch;

                        for (int x = 0; x < s.w; x++) {
                            s.alpha[(size_t)y * (size_t)s.w + (size_t)x] = row[x * 4 + 3];
                        }
                    }
                    SDL_DestroySurface(rgba);
                } else {
                    s.alpha.assign((size_t)s.w * (size_t)s.h, 255);
                }
                SDL_DestroySurface(surf);
            }
        }
    }
    return s.texture ? &s : nullptr;
}
