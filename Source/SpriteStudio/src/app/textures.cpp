/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/textures.h"

ImTextureID Textures::in_place(const std::string &place, const Picture &picture)
{
    if (!renderer) {
        return 1;
    }
    Place &p = places[place];
    const bool made = !p.texture;

    if (made) {
        p.texture.reset(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, PICTURE_SIZE,
                                          PICTURE_SIZE));
        SDL_SetTextureBlendMode(p.texture.get(), SDL_BLENDMODE_BLEND);
    }
    if (made || !(p.shown == picture)) {
        SDL_UpdateTexture(p.texture.get(), nullptr, picture.rgba.data(), PICTURE_SIZE * 4);
        p.shown = picture;
    }
    return (ImTextureID)(intptr_t)p.texture.get();
}

Textures::Loaded Textures::sprite(const std::string &name)
{
    if (!renderer) {
        return {1, 32, 32};
    }
    const auto [at, is_new] = files.try_emplace(name);
    auto &[texture, loaded] = at->second;

    if (is_new) {
        if (std::string err; !sprites) { /* what is wrong with them says whoever lists them */
            sprites.emplace().load(graphics, err);
        }
        const int at_place = sprites->find(name);
        const std::string file = at_place < 0 ? "" : sprites->pictures()[(size_t)at_place].file;

        if (SDL_Surface *s = file.empty() ? nullptr : SDL_LoadPNG((graphics + "/" + file + ".png").c_str())) {
            texture.reset(SDL_CreateTextureFromSurface(renderer, s));
            loaded = {(ImTextureID)(intptr_t)texture.get(), (float)s->w, (float)s->h};
            SDL_DestroySurface(s);
        }
    }
    return loaded;
}
