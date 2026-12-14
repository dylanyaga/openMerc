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
#include <algorithm>
#include <filesystem>

bool SpriteFiles::scan(const std::string &gfx, std::string &err)
{
    namespace fs = std::filesystem;

    root = gfx;
    has.assign(MAX_SPRITE, false);
    found = 0;
    std::error_code ec;

    for (const auto &e : fs::directory_iterator(gfx, ec)) {
        const std::string name = e.path().filename().string();
        int nr = 0;
        bool digits = e.path().extension() == ".png" && name.size() == 9;

        for (size_t i = 0; digits && i < 5; i++) {
            digits = name[i] >= '0' && name[i] <= '9';
            nr = nr * 10 + (name[i] - '0');
        }
        if (digits && nr > 0 && nr < MAX_SPRITE && !has[(size_t)nr]) { /* stone_red.png and the like are not sprites */
            has[(size_t)nr] = true;
            found++;
        }
    }
    if (!found) {
        err = gfx + ": no sprites found (expected NNNNN.png files)";
    }
    return found > 0;
}

std::vector<int> SpriteFiles::all() const
{
    std::vector<int> out;

    for (int nr = 1; nr < (int)has.size(); nr++) {
        if (has[(size_t)nr]) {
            out.push_back(nr);
        }
    }
    return out;
}

int SpriteFiles::next_free(int from, int to) const
{
    for (int nr = std::max(from, 1); nr <= to && nr < MAX_SPRITE; nr++) {
        if (!has[(size_t)nr]) {
            return nr;
        }
    }
    return -1;
}

bool SpriteFiles::import_png(const std::string &source, int nr, bool for_item, std::string &err)
{
    const int top = for_item ? ITEM_SPRITE_MAX : CLIENT_SPRITE_MAX;

    if (nr < 1 || nr > top) {
        err = "the number must be 1 to " + std::to_string(top) + (for_item ? " (an item's sprite holds no more)" : "");
        return false;
    }
    if (has[(size_t)nr]) {
        err = "sprite " + std::to_string(nr) + " already has a picture";
        return false;
    }
    SDL_Surface *s = SDL_LoadPNG(source.c_str());

    if (!s) {
        err = source + ": not a PNG picture I can read";
        return false;
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    const int w = s->w, h = s->h;

    SDL_DestroySurface(s);
    if (!c) {
        err = source + ": cannot convert the picture";
        return false;
    }
    if (w > NEW_SPRITE_SIZE_MAX || h > NEW_SPRITE_SIZE_MAX) {
        SDL_DestroySurface(c);
        err = "the picture is " + std::to_string(w) + " x " + std::to_string(h) + ": at most " +
              std::to_string(NEW_SPRITE_SIZE_MAX) + " on a side";
        return false;
    }
    char name[16];

    snprintf(name, sizeof(name), "%05d.png", nr);
    const std::string target = root + "/" + name;
    const bool saved = SDL_SavePNG(c, target.c_str());

    SDL_DestroySurface(c);
    if (!saved) {
        err = target + ": " + SDL_GetError();
        return false;
    }
    has[(size_t)nr] = true;
    found++;
    return true;
}

std::string SpriteFiles::path(int nr) const
{
    char name[16];

    if (nr <= 0 || nr >= MAX_SPRITE || !has[(size_t)nr]) {
        return "";
    }
    snprintf(name, sizeof(name), "%05d.png", nr);
    return root + "/" + name;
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
