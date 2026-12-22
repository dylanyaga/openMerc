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
#include "gfx/art_fit.h"

bool SpriteFiles::scan(const std::string &gfx, std::string &err)
{
    namespace fs = std::filesystem;

    root = gfx;
    has.assign(MAX_SPRITE, false);
    held.assign(MAX_SPRITE, false);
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

void SpriteFiles::hold(int first, int count)
{
    for (int nr = std::max(first, 1); nr < first + count && nr < MAX_SPRITE; nr++) {
        held[(size_t)nr] = true;
    }
}

int SpriteFiles::next_free(int from, int to) const
{
    for (int nr = std::max(from, 1); nr <= to && nr < MAX_SPRITE; nr++) {
        if (!has[(size_t)nr] && !is_held(nr)) {
            return nr;
        }
    }
    return -1;
}

int SpriteFiles::next_run(int count, int from, int to) const
{
    int run = 0;

    for (int nr = std::max(from, 1); nr <= to && nr < MAX_SPRITE; nr++) {
        run = has[(size_t)nr] || is_held(nr) ? 0 : run + 1;
        if (run == count) {
            return nr - count + 1;
        }
    }
    return -1;
}

int SpriteFiles::next_block(int size) const
{
    const int sets = (CLIENT_SPRITE_MAX + 1 - CHARACTER_SET_FIRST) / size;

    for (int base = CHARACTER_SET_FIRST + (sets - 1) * size; base >= FIRST_NEW_SPRITE; base -= size) {
        if (next_run(size, base, base + size - 1) == base) {
            return base;
        }
    }
    return -1;
}

void SpriteFiles::forget(int nr)
{
    if (nr > 0 && nr < MAX_SPRITE) {
        if (has[(size_t)nr]) {
            has[(size_t)nr] = false;
            found--;
        }
        held[(size_t)nr] = false;
    }
}

namespace {

/* saves each picture to NNNNN.png.tmp, then renames them all; on any failure no picture file is left or changed */
bool save_pngs(const std::string &root, const std::vector<SDL_Surface *> &pics, const std::vector<int> &numbers,
               std::string &err)
{
    namespace fs = std::filesystem;
    std::vector<fs::path> temps, targets;
    std::error_code ec;
    auto drop = [&](size_t renamed) { /* renamed = how many are already in place */
                                      for (size_t i = 0; i < temps.size(); i++) {
                                          fs::remove(i < renamed ? targets[i] : temps[i], ec);
                                      }
    };

    for (size_t i = 0; i < pics.size(); i++) {
        char name[16];

        snprintf(name, sizeof(name), "%05d.png", numbers[i]);
        targets.push_back(fs::path(root) / name);
        temps.push_back(fs::path(root) / (std::string(name) + ".tmp"));
        if (fs::exists(targets.back(), ec)) { /* never replace a picture */
            err = targets.back().string() + ": already exists";
            drop(0);
            return false;
        }
        SDL_Surface *whole = pad_to_blocks(pics[i]);
        const bool written = whole && SDL_SavePNG(whole, temps.back().string().c_str());

        SDL_DestroySurface(whole);
        if (!written) {
            err = targets.back().string() + ": " + SDL_GetError();
            drop(0);
            return false;
        }
    }
    for (size_t i = 0; i < temps.size(); i++) {
        fs::rename(temps[i], targets[i], ec);
        if (ec) {
            err = targets[i].string() + ": " + ec.message();
            drop(i);
            return false;
        }
    }
    return true;
}

} // namespace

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
    const bool saved = save_pngs(root, {c}, {nr}, err);

    SDL_DestroySurface(c);
    if (!saved) {
        return false;
    }
    has[(size_t)nr] = true;
    found++;
    return true;
}

bool SpriteFiles::import_surfaces(const std::vector<SDL_Surface *> &pics, const std::vector<int> &wanted,
                                  std::vector<int> &made, std::string &err)
{
    std::vector<int> numbers;
    std::vector<bool> taken = has;
    int at = FIRST_NEW_SPRITE;

    made.clear();
    for (size_t i = 0; i < pics.size(); i++) {
        int nr = i < wanted.size() ? wanted[i] : 0;

        if (pics[i]->w > NEW_SPRITE_SIZE_MAX || pics[i]->h > NEW_SPRITE_SIZE_MAX) {
            err = "a picture is " + std::to_string(pics[i]->w) + " x " + std::to_string(pics[i]->h) + ": at most " +
                  std::to_string(NEW_SPRITE_SIZE_MAX) + " on a side";
            return false;
        }
        if (nr < 1 || nr > ITEM_SPRITE_MAX || taken[(size_t)nr] || is_held(nr)) {
            while (at <= ITEM_SPRITE_MAX && (taken[(size_t)at] || is_held(at))) {
                at++;
            }
            if (at > ITEM_SPRITE_MAX) {
                err = "there are no free sprite numbers left";
                return false;
            }
            nr = at;
        }
        taken[(size_t)nr] = true;
        numbers.push_back(nr);
    }
    if (!save_pngs(root, pics, numbers, err)) {
        return false;
    }
    for (int nr : numbers) {
        has[(size_t)nr] = true;
        found++;
    }
    made = numbers;
    return true;
}

bool SpriteFiles::import_sheet(const std::string &source, int cols, int rows, int first, std::vector<int> &made,
                               std::string &err)
{
    made.clear();
    if (cols < 1 || rows < 1 || cols * rows > 400) {
        err = "a sheet is 1 to 400 cells";
        return false;
    }
    SDL_Surface *s = SDL_LoadPNG(source.c_str());

    if (!s) {
        err = source + ": not a PNG picture I can read";
        return false;
    }
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);

    SDL_DestroySurface(s);
    if (!c) {
        err = source + ": cannot convert the picture";
        return false;
    }
    if (c->w % cols || c->h % rows) {
        err = "the picture is " + std::to_string(c->w) + " x " + std::to_string(c->h) + ": it does not divide into " +
              std::to_string(cols) + " x " + std::to_string(rows) + " equal cells";
        SDL_DestroySurface(c);
        return false;
    }
    const int cw = c->w / cols, ch = c->h / rows;

    if (cw > NEW_SPRITE_SIZE_MAX || ch > NEW_SPRITE_SIZE_MAX) {
        err = "a cell is " + std::to_string(cw) + " x " + std::to_string(ch) + ": at most " +
              std::to_string(NEW_SPRITE_SIZE_MAX) + " on a side";
        SDL_DestroySurface(c);
        return false;
    }
    std::vector<SDL_Surface *> cells;
    bool ok = true;

    for (int r = 0; r < rows && ok; r++) {
        for (int k = 0; k < cols && ok; k++) {
            SDL_Surface *cell = SDL_CreateSurface(cw, ch, SDL_PIXELFORMAT_RGBA32);
            const SDL_Rect from = {k * cw, r * ch, cw, ch};

            if (!cell || !SDL_SetSurfaceBlendMode(c, SDL_BLENDMODE_NONE) || !SDL_BlitSurface(c, &from, cell, nullptr)) {
                err = SDL_GetError();
                ok = false;
                if (cell) {
                    SDL_DestroySurface(cell);
                }
                break;
            }
            bool empty = true;

            for (int y = 0; y < ch && empty; y++) {
                const unsigned char *row = (const unsigned char *)cell->pixels + (size_t)y * (size_t)cell->pitch;

                for (int x = 0; x < cw && empty; x++) {
                    empty = row[x * 4 + 3] == 0;
                }
            }
            if (empty) {
                SDL_DestroySurface(cell);
            } else {
                cells.push_back(cell);
            }
        }
    }
    SDL_DestroySurface(c);
    std::vector<int> numbers;
    int at = first;

    for (size_t i = 0; ok && i < cells.size(); i++) {
        at = next_free(at, CLIENT_SPRITE_MAX);
        if (at < 1 || at > CLIENT_SPRITE_MAX) {
            err = "there are not enough free sprite numbers from " + std::to_string(first);
            ok = false;
            break;
        }
        numbers.push_back(at++);
    }
    if (ok && cells.empty()) {
        err = "every cell is empty";
        ok = false;
    }
    if (ok && !save_pngs(root, cells, numbers, err)) {
        ok = false;
    }
    for (size_t i = 0; ok && i < cells.size(); i++) {
        has[(size_t)numbers[i]] = true;
        found++;
        made.push_back(numbers[i]);
    }
    for (SDL_Surface *cell : cells) {
        SDL_DestroySurface(cell);
    }
    return ok;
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
    SDL_Surface *s = path.empty() ? nullptr : SDL_LoadPNG(path.c_str()); /* empty: a sprite without a file */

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
