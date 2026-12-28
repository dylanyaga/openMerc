/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "fit/compare.h"

#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_error.h>
#include <algorithm>
#include <cmath>

#include "Common/char_motion.h"
#include "Common/sprite_book.h"

namespace {

/* how far two colours are apart, 0 to 1 */
double apart(const uint8_t *a, const uint8_t *b)
{
    const double r = a[0] - b[0], g = a[1] - b[1], blue = a[2] - b[2];

    return std::sqrt((r * r + g * g + blue * blue) / 3) / 255;
}

/* calls `both` or `one` for the pixels that are solid in both or in one of them */
template <class Both, class One> void each_pixel(const Picture &a, const Picture &b, const Both &both, const One &one)
{
    for (size_t i = 0; i < a.rgba.size(); i += 4) {
        if (a.rgba[i + 3] && b.rgba[i + 3]) {
            both(apart(&a.rgba[i], &b.rgba[i]));
        } else if (a.rgba[i + 3] || b.rgba[i + 3]) {
            one();
        }
    }
}

bool read_picture(const std::string &path, Picture &out)
{
    SDL_Surface *file = SDL_LoadPNG(path.c_str());
    SDL_Surface *s = file ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : nullptr;
    const bool fits = s && s->w == PICTURE_SIZE && s->h == PICTURE_SIZE;

    for (int y = 0; fits && y < PICTURE_SIZE; y++) {
        const uint8_t *row = (const uint8_t *)s->pixels + y * s->pitch;

        std::copy(row, row + PICTURE_SIZE * 4, &out.rgba[(size_t)(y * PICTURE_SIZE) * 4]);
    }
    SDL_DestroySurface(s);
    SDL_DestroySurface(file);
    return fits;
}

/* which motion each offset belongs to, in the order of the pictures */
std::vector<SetPicture> plan()
{
    return set_pictures(PoseSet{});
}

} // namespace

Likeness compare(const Picture &a, const Picture &b)
{
    Likeness l;

    each_pixel(
            a, b,
            [&l](double d) {
                l.shared++;
                l.either++;
                l.apart += d;
            },
            [&l] { l.either++; });
    return l;
}

double resemblance(const Picture &a, const Picture &b)
{
    constexpr double TELLS = 2.5; /* colours so many times nearer than black and white count as different things */
    double alike = 0;
    int either = 0;

    each_pixel(
            a, b,
            [&](double d) {
                alike += 1 - std::min(1.0, d * TELLS);
                either++;
            },
            [&either] { either++; });
    return either ? alike / either : 1;
}

bool load_original(const std::string &graphics, const std::string &sprite, PictureSet &out, std::string &err)
{
    SpriteBook sprites;

    out.clear();
    if (!sprites.load(graphics, err)) {
        return false;
    }
    const auto at = std::ranges::find(sprites.sprites(), sprite, &NamedSprite::name);

    if (at == sprites.sprites().end() || at->set.empty()) {
        err = "There is no " + sprite + " in " + graphics;
        return false;
    }
    for (const SetPicture &p : plan()) {
        Picture picture;

        if (p.offset < CHARACTER_PLACES && !at->set[(size_t)p.offset].empty() &&
            read_picture(graphics + "/" + at->set[(size_t)p.offset] + ".png", picture)) {
            out[p.offset] = picture;
        }
    }
    if (out.empty()) {
        err = "The pictures of " + sprite + " are not 64 x 64 pixels large";
    }
    return !out.empty();
}

std::string comparison(const PictureSet &original, const PictureSet &copy)
{
    struct Line {
        std::string motion;
        Likeness sum;
        double lowest = 1;
        int lowest_at = 0, pictures = 0;
    };
    std::vector<Line> lines;
    Line all = {.motion = "all"};

    for (const SetPicture &p : plan()) {
        const auto a = original.find(p.offset), b = copy.find(p.offset);

        if (a == original.end() || b == copy.end()) {
            continue;
        }
        if (std::ranges::find(lines, p.motion, &Line::motion) == lines.end()) {
            lines.push_back({.motion = p.motion});
        }
        const Likeness l = compare(a->second, b->second);

        for (Line *line : {&*std::ranges::find(lines, p.motion, &Line::motion), &all}) {
            line->sum += l;
            line->pictures++;
            if (l.overlap() < line->lowest) {
                line->lowest = l.overlap();
                line->lowest_at = p.offset;
            }
        }
    }
    std::string text = "motion         pictures  overlap  lowest (picture)  colours apart\n";

    lines.push_back(all);
    for (const Line &l : lines) {
        char row[128];

        snprintf(row, sizeof(row), "%-14s %8d  %7.3f  %6.3f (%d)%*s  %13.3f\n", l.motion.c_str(), l.pictures,
                 l.sum.overlap(), l.lowest, l.lowest_at, 7 - (int)std::to_string(l.lowest_at).size(), "",
                 l.sum.colour());
        text += row;
    }
    return text;
}

bool save_sheet(const PictureSet &original, const PictureSet &copy, const std::string &motion, const std::string &path,
                std::string &err)
{
    constexpr int ZOOM = 4, COLUMNS = 8, CELL = PICTURE_SIZE * ZOOM;
    std::vector<int> offsets;

    for (const SetPicture &p : plan()) {
        if (motion == p.motion) {
            offsets.push_back(p.offset);
        }
    }
    if (offsets.empty()) {
        err = "Unknown motion: " + motion;
        return false;
    }
    const int rows = ((int)offsets.size() + COLUMNS - 1) / COLUMNS;
    SDL_Surface *sheet = SDL_CreateSurface(COLUMNS * CELL, rows * 2 * CELL, SDL_PIXELFORMAT_RGBA32);

    if (!sheet) {
        err = SDL_GetError();
        return false;
    }
    SDL_FillSurfaceRect(sheet, nullptr, SDL_MapSurfaceRGB(sheet, 120, 125, 120));
    for (size_t i = 0; i < offsets.size(); i++) {
        const int column = (int)i % COLUMNS, row = (int)i / COLUMNS * 2;

        for (const PictureSet *set : {&original, &copy}) {
            const auto p = set->find(offsets[i]);

            for (int y = 0; p != set->end() && y < CELL; y++) {
                uint8_t *to = (uint8_t *)sheet->pixels + ((row + (set == &copy)) * CELL + y) * sheet->pitch;

                for (int x = 0; x < CELL; x++) {
                    if (p->second.solid(x / ZOOM, y / ZOOM)) {
                        std::copy_n(p->second.at(x / ZOOM, y / ZOOM), 4, to + (column * CELL + x) * 4);
                    }
                }
            }
        }
    }
    const bool saved = SDL_SavePNG(sheet, path.c_str());

    if (!saved) {
        err = path + ": " + SDL_GetError();
    }
    SDL_DestroySurface(sheet);
    return saved;
}
