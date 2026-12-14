/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/sprite_files.h"

#include <SDL3/SDL_surface.h>
#include <filesystem>

namespace {
const char *const FOLDERS[] = {"gx00", "loose", "pnglib"};
}

bool SpriteFiles::scan(const std::string &gfx, std::string &err)
{
    namespace fs = std::filesystem;

    root = gfx;
    folder.assign(MAX_SPRITE, -1);
    found = 0;
    for (int f = 0; f < 3; f++) {
        std::error_code ec;

        for (const auto &e : fs::directory_iterator(fs::path(gfx) / FOLDERS[f], ec)) {
            const std::string name = e.path().filename().string();
            int nr = 0;

            if (e.path().extension() != ".png" || name.size() != 9) {
                continue;
            }
            for (int i = 0; i < 5; i++) {
                nr = nr * 10 + (name[(size_t)i] - '0');
            }
            if (nr > 0 && nr < MAX_SPRITE && folder[(size_t)nr] < 0) {
                folder[(size_t)nr] = (signed char)f;
                found++;
            }
        }
    }
    if (!found) {
        err = gfx + ": no sprites found (expected gx00/, loose/ and pnglib/ with NNNNN.png files)";
    }
    return found > 0;
}

std::vector<int> SpriteFiles::all() const
{
    std::vector<int> out;

    for (int nr = 1; nr < (int)folder.size(); nr++) {
        if (folder[(size_t)nr] >= 0) {
            out.push_back(nr);
        }
    }
    return out;
}

std::string SpriteFiles::path(int nr) const
{
    char name[16];

    if (nr <= 0 || nr >= MAX_SPRITE || folder[(size_t)nr] < 0) {
        return "";
    }
    snprintf(name, sizeof(name), "%05d.png", nr);
    return root + "/" + FOLDERS[folder[(size_t)nr]] + "/" + name;
}

SpriteInfo read_sprite_info(const std::string &path)
{
    SpriteInfo info;
    SDL_Surface *s = SDL_LoadPNG(path.c_str());

    if (!s) {
        return info;
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(s);
    if (!c) {
        return info;
    }
    unsigned long long r = 0, g = 0, b = 0, n = 0;

    for (int y = 0; y < c->h; y++) {
        const unsigned char *p = (const unsigned char *)c->pixels + (size_t)y * (size_t)c->pitch;

        for (int x = 0; x < c->w; x++, p += 4) {
            if (p[3] >= 128) {
                r += p[0];
                g += p[1];
                b += p[2];
                n++;
            }
        }
    }
    info.ok = true;
    info.w = c->w;
    info.h = c->h;
    if (n) {
        info.r = (unsigned char)(r / n);
        info.g = (unsigned char)(g / n);
        info.b = (unsigned char)(b / n);
    }
    info.coverage = (float)n / (float)(c->w * c->h);
    SDL_DestroySurface(c);
    return info;
}
