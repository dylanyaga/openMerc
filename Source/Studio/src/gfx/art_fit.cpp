/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "gfx/art_fit.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

Uint8 *pixel(SDL_Surface *s, int x, int y)
{
    return (Uint8 *)s->pixels + (size_t)y * (size_t)s->pitch + (size_t)x * 4;
}

int round_up(int v)
{
    return (std::max(v, 1) + ART_BLOCK - 1) / ART_BLOCK * ART_BLOCK;
}

SDL_Surface *clear_surface(int w, int h)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);

    if (s) {
        SDL_FillSurfaceRect(s, nullptr, 0);
    }
    return s;
}

/* copies the pixel at (sx, sy) of `from` to (dx, dy) of `to` when both are inside */
void copy_pixel(SDL_Surface *from, int sx, int sy, SDL_Surface *to, int dx, int dy)
{
    if (dx >= 0 && dy >= 0 && dx < to->w && dy < to->h && sx >= 0 && sy >= 0 && sx < from->w && sy < from->h) {
        SDL_memcpy(pixel(to, dx, dy), pixel(from, sx, sy), 4);
    }
}

void key_out(SDL_Surface *s, const FitOptions &opt)
{
    for (int y = 0; y < s->h; y++) {
        for (int x = 0; x < s->w; x++) {
            Uint8 *p = pixel(s, x, y);

            if (std::abs(p[0] - opt.key_r) <= opt.tolerance && std::abs(p[1] - opt.key_g) <= opt.tolerance &&
                std::abs(p[2] - opt.key_b) <= opt.tolerance) {
                p[0] = p[1] = p[2] = p[3] = 0;
            }
        }
    }
}

/* a box in coordinates from the standing point: x from the middle, y from the bottom (negative upward) */
struct Box {
    int left = 1 << 20, top = 1 << 20, right = -(1 << 20), bottom = -(1 << 20); /* right and bottom are past it */
    bool empty() const
    {
        return right <= left;
    }
};

void grow(Box &box, SDL_Surface *s, SDL_Point by)
{
    for (int y = 0; y < s->h; y++) {
        for (int x = 0; x < s->w; x++) {
            if (pixel(s, x, y)[3]) {
                box.left = std::min(box.left, x - s->w / 2 + by.x);
                box.right = std::max(box.right, x - s->w / 2 + 1 + by.x);
                box.top = std::min(box.top, y - s->h + by.y);
                box.bottom = std::max(box.bottom, y - s->h + 1 + by.y);
            }
        }
    }
}

/* scaled by `factor`: each new pixel is the average of the old ones it covers, weighted by their opacity */
SDL_Surface *scaled(SDL_Surface *s, double factor)
{
    const int w = std::max(1, (int)std::lround(s->w * factor)), h = std::max(1, (int)std::lround(s->h * factor));
    SDL_Surface *out = clear_surface(w, h);

    for (int y = 0; out && y < h; y++) {
        const int y0 = y * s->h / h, y1 = std::max(y0 + 1, (y + 1) * s->h / h);

        for (int x = 0; x < w; x++) {
            const int x0 = x * s->w / w, x1 = std::max(x0 + 1, (x + 1) * s->w / w);
            long long r = 0, g = 0, b = 0, a = 0;

            for (int v = y0; v < y1; v++) {
                for (int u = x0; u < x1; u++) {
                    const Uint8 *p = pixel(s, u, v);

                    r += p[0] * p[3];
                    g += p[1] * p[3];
                    b += p[2] * p[3];
                    a += p[3];
                }
            }
            if (a) {
                Uint8 *p = pixel(out, x, y);

                p[0] = (Uint8)(r / a);
                p[1] = (Uint8)(g / a);
                p[2] = (Uint8)(b / a);
                p[3] = (Uint8)(a / ((long long)(y1 - y0) * (x1 - x0)));
            }
        }
    }
    return out;
}

/* s on a canvas of cw x ch with its standing point moved to the canvas's, then by (dx, dy) */
SDL_Surface *placed(SDL_Surface *s, int cw, int ch, int dx, int dy)
{
    SDL_Surface *out = clear_surface(cw, ch);

    for (int y = 0; out && y < s->h; y++) {
        for (int x = 0; x < s->w; x++) {
            if (pixel(s, x, y)[3]) {
                copy_pixel(s, x, y, out, cw / 2 + (x - s->w / 2) + dx, ch + (y - s->h) + dy);
            }
        }
    }
    return out;
}

} // namespace

void free_frames(std::vector<SDL_Surface *> &pics)
{
    for (SDL_Surface *s : pics) {
        SDL_DestroySurface(s);
    }
    pics.clear();
}

std::vector<SDL_Surface *> fit_frames(const std::vector<SDL_Surface *> &pics, const FitOptions &opt, int most,
                                      std::string &err, const std::vector<SDL_Point> *nudge)
{
    std::vector<SDL_Surface *> work, out;
    Box box;
    const auto by = [nudge](size_t i) {
        return nudge && i < nudge->size() ? (*nudge)[i] : SDL_Point{0, 0};
    };

    for (SDL_Surface *s : pics) {
        SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);

        if (!c) {
            err = SDL_GetError();
            free_frames(work);
            return out;
        }
        if (opt.key) {
            key_out(c, opt);
        }
        grow(box, c, by(work.size()));
        work.push_back(c);
    }
    if (box.empty()) {
        err = "The pictures are empty.";
        free_frames(work);
        return out;
    }
    double factor = 1;

    if (opt.height > 0 && opt.height != box.bottom - box.top) {
        factor = (double)opt.height / (box.bottom - box.top);
        Box again;

        for (size_t i = 0; i < work.size(); i++) {
            SDL_Surface *smaller = scaled(work[i], factor);

            SDL_DestroySurface(work[i]);
            work[i] = smaller;
            grow(again, smaller, by(i));
        }
        box = again;
    }
    /* where the standing point is shifted to */
    const int dx = opt.move_x + (opt.trim ? -(box.left + box.right) / 2 : 0);
    const int dy = -opt.lift + (opt.trim ? -box.bottom : 0);
    const int half = std::max(std::abs(box.left + dx), std::abs(box.right + dx));
    const int cw = round_up(half * 2), ch = round_up(-(box.top + dy));

    if (cw > most || ch > most) {
        err = "The result would be " + std::to_string(cw) + " x " + std::to_string(ch) + ", but the limit is " +
              std::to_string(most) + " on a side.";
        free_frames(work);
        return out;
    }
    for (size_t i = 0; i < work.size(); i++) {
        out.push_back(placed(work[i], cw, ch, dx + by(i).x, dy + by(i).y));
    }
    free_frames(work);
    return out;
}

SDL_Surface *pad_to_blocks(SDL_Surface *pic)
{
    SDL_Surface *c = SDL_ConvertSurface(pic, SDL_PIXELFORMAT_RGBA32);

    if (!c || (c->w % ART_BLOCK == 0 && c->h % ART_BLOCK == 0)) {
        return c;
    }
    SDL_Surface *out = placed(c, round_up(c->w), round_up(c->h), 0, 0);

    SDL_DestroySurface(c);
    return out;
}

SDL_Surface *floor_tile(SDL_Surface *pic, std::string &err)
{
    if (pic->w != ART_BLOCK || (pic->h != ART_BLOCK && pic->h != ART_BLOCK / 2)) {
        err = "A floor picture must be 32 x 32, or 32 x 16 for the diamond alone.";
        return nullptr;
    }
    SDL_Surface *c = SDL_ConvertSurface(pic, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *out = c ? clear_surface(ART_BLOCK, ART_BLOCK) : nullptr;

    /* the game's diamond: rows 17 to 31, four pixels wider each row up to the full width in row 24 */
    for (int y = 17; out && y < ART_BLOCK; y++) {
        const int inset = 2 * std::abs(y - 24);

        for (int x = inset; x < ART_BLOCK - inset; x++) {
            copy_pixel(c, x, y - (ART_BLOCK - c->h), out, x, y);
        }
    }
    SDL_DestroySurface(c);
    if (!out) {
        err = SDL_GetError();
    }
    return out;
}

std::vector<SDL_Surface *> floor_tiles(const std::vector<SDL_Surface *> &pics, const FitOptions &opt, std::string &err)
{
    std::vector<SDL_Surface *> out;

    for (SDL_Surface *p : pics) {
        SDL_Surface *c = SDL_ConvertSurface(p, SDL_PIXELFORMAT_RGBA32);

        if (c && opt.key) {
            key_out(c, opt);
        }
        if (c && c->w != ART_BLOCK) {
            SDL_Surface *sized = scaled(c, (double)ART_BLOCK / c->w);

            SDL_DestroySurface(c);
            c = sized;
        }
        SDL_Surface *tile = c ? floor_tile(c, err) : nullptr;

        SDL_DestroySurface(c);
        if (!tile) {
            if (err.empty()) {
                err = SDL_GetError();
            }
            free_frames(out);
            break;
        }
        out.push_back(tile);
    }
    return out;
}

SDL_Surface *lowered(SDL_Surface *pic, int keep)
{
    SDL_Surface *c = SDL_ConvertSurface(pic, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *out = c ? clear_surface(c->w, round_up(std::min(keep, c->h))) : nullptr;

    for (int y = std::max(0, c ? c->h - keep : 0); out && y < c->h; y++) {
        for (int x = 0; x < c->w; x++) {
            copy_pixel(c, x, y, out, x, out->h - (c->h - y));
        }
    }
    SDL_DestroySurface(c);
    return out;
}
