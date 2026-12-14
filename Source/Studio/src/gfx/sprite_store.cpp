#include "gfx/sprite_store.h"

SpriteStore::~SpriteStore()
{
    for (Sprite &s : sprites) {
        if (s.texture) {
            SDL_DestroyTexture(s.texture);
        }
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
