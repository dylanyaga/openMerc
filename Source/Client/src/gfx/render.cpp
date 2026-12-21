/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "app/app.h"
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <time.h>
#include <math.h>
#include "platform/platform.h"
#include "gfx/software_renderer.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"
#include <png.h>

/* the software renderer draws RGB565: the colours of the game (0xRRGGBB) are cut down to it */
static unsigned short to565(color_t c)
{
    return (unsigned short)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F));
}

/*
 * SoftwareRenderer's drawing (gfx/software_renderer.h). Everything is drawn
 * into memory: the back buffer (sur1/sur2, the canvas, RGB565), from the
 * sprites and the tile cache (SpriteCache, sprite_cache.cpp: suro, 1024x2048
 * RGB565, i.e. 32x64 tiles of 32x32). flip() hands the finished frame to the
 * platform once. This replaced DirectDraw surfaces, whose per-draw locks and
 * blits ran at ~1 fps under modern Windows' DirectDraw emulation. The
 * sur1/sur2/suro names and render_get_ptr()/render_release_ptr() are kept so
 * the drawing code is unchanged.
 */

#define TILE         32
#define current_tick app().platform->ticks_ms()

#define CACHE_W 1024 /* largest sprite cache the original tried (vtab[0]) */
#define CACHE_H 2048

void SoftwareRenderer::render_clear(void)
{
    unsigned short *ptr;
    int n;

    ptr = render_get_ptr(sur1);
    if (!ptr) {
        return;
    }
    if (ptr) {
        for (n = 0; n < MAXX1 * MAXY1; n++) {
            ptr[n] = 0;
        }
    }
    render_release_ptr(sur1);

    ptr = render_get_ptr(sur2);
    if (!ptr) {
        return;
    }
    if (ptr) {
        for (n = 0; n < MAXX1 * MAXY1; n++) {
            ptr[n] = 0;
        }
    }
    render_release_ptr(sur2);

    ptr = render_get_ptr(cache.suro);
    if (!ptr) {
        return;
    }
    if (ptr) {
        for (n = 0; n < cache.MAXCACHE * 1024; n++) {
            ptr[n] = 0;
        }
    }
    render_release_ptr(cache.suro);
}

int SoftwareRenderer::init(int x, int y)
{
    MAXX = MAXX1 = x;
    MAXY = MAXY1 = y;

    back_surf.w = x;
    back_surf.h = y;
    back_surf.mem = (unsigned short *)calloc((size_t)x * y, sizeof(unsigned short));

    cache.cache_surf.w = CACHE_W;
    cache.cache_surf.h = CACHE_H;
    cache.cache_surf.mem = (unsigned short *)calloc((size_t)CACHE_W * CACHE_H, sizeof(unsigned short));

    if (!back_surf.mem || !cache.cache_surf.mem) {
        DDERR = "out of memory";
        return -1;
    }

    sur1 = sur2 = &back_surf;
    cache.suro = &cache.cache_surf;

    cache.MAXXOVER = CACHE_W;
    cache.cachex = CACHE_W / TILE;
    cache.cachey = CACHE_H / TILE;
    cache.MAXCACHE = min(65535, cache.cachex * cache.cachey);

    if (app().platform->video_init(x, y)) {
        DDERR = "could not create the game window";
        return -2;
    }

    render_clear();

    return 0;
}

/* a new canvas size (a layout change or a resized window): the frame
   buffer and the shadow map follow, the platform presents it at a
   whole-number scale (integer_scale) or stretched to fit */
int SoftwareRenderer::resize(int w, int h, int integer_scale)
{
    unsigned short *mem;

    if (w == MAXX && h == MAXY) {
        return app().platform->video_resize(w, h, integer_scale);
    }
    mem = (unsigned short *)calloc((size_t)w * h, sizeof(unsigned short));
    if (!mem) {
        return -1;
    }
    free(back_surf.mem);
    back_surf.mem = mem;
    back_surf.w = w;
    back_surf.h = h;
    MAXX = MAXX1 = w;
    MAXY = MAXY1 = h;
    free(shadowmap);
    shadowmap = NULL;
    return app().platform->video_resize(w, h, integer_scale);
}

void SoftwareRenderer::deinit(void)
{
    app().platform->video_deinit();
    sur1 = sur2 = cache.suro = NULL;
    free(back_surf.mem);
    free(cache.cache_surf.mem);
    back_surf.mem = NULL;
    cache.cache_surf.mem = NULL;
}
void SoftwareRenderer::showbar(int xf, int yf, int xs, int ys, color_t color)
{
    const unsigned short col = to565(color);
    unsigned short *ptr;
    int x, y, off;
    int xt, yt, r, g, b;

    ptr = render_get_ptr(sur2);
    if (ptr == NULL) {
        return;
    }

    xt = xf + xs;
    yt = yf + ys;

    for (y = yf; y < yt; y++) {
        for (x = xf, off = y * MAXX + xf; x < xt; x++, off++) {
            switch (RGBM) {
            case 0: // 565
                r = ((ptr[off] & 0xF800) >> 11) + ((col & 0xF800) >> 11);
                g = ((ptr[off] & 0x07E0) >> 5) + ((col & 0x07E0) >> 5);
                b = (ptr[off] & 0x001F) + (col & 0x001F);

                r /= 3;
                g /= 3;
                b /= 3;

                ptr[off] = (unsigned short)((r << 11) + (g << 5) + b);
                break;
            case 1: // 555
                r = ((ptr[off] & 0x7C00) >> 10) + ((col & 0x7C00) >> 10);
                g = ((ptr[off] & 0x03E0) >> 5) + ((col & 0x03E0) >> 5);
                b = (ptr[off] & 0x001F) + (col & 0x001F);

                r /= 3;
                g /= 3;
                b /= 3;

                ptr[off] = (unsigned short)((r << 10) + (g << 5) + b);
                break;
            case 2: // 555
                b = ((ptr[off] & 0x7C00) >> 10) + ((col & 0x7C00) >> 10);
                g = ((ptr[off] & 0x03E0) >> 5) + ((col & 0x03E0) >> 5);
                r = (ptr[off] & 0x001F) + (col & 0x001F);

                r /= 3;
                g /= 3;
                b /= 3;

                ptr[off] = (unsigned short)((b << 10) + (g << 5) + r);
                break;
            }
        }
    }

    render_release_ptr(sur2);
}

/* solid rectangle, clipped to the screen (used by the setup screen) */
/* blend every pixel of a rectangle that isn't bg halfway towards bg: dims
   what was drawn there (e.g. text) without touching the cache.background */
void SoftwareRenderer::dimrect(int xf, int yf, int xs, int ys, color_t color)
{
    const unsigned short bg = to565(color);
    unsigned short *ptr, half_bg = (unsigned short)((bg >> 1) & 0x7BEF);
    int x, y;

    if (xf < 0) {
        xs += xf;
        xf = 0;
    }
    if (yf < 0) {
        ys += yf;
        yf = 0;
    }
    if (xf + xs > MAXX) {
        xs = MAXX - xf;
    }
    if (yf + ys > MAXY) {
        ys = MAXY - yf;
    }
    ptr = render_get_ptr(sur2);
    if (!ptr || xs <= 0 || ys <= 0) {
        return;
    }
    for (y = yf; y < yf + ys; y++) {
        for (x = xf; x < xf + xs; x++) {
            unsigned short *p = &ptr[y * MAXX + x];

            if (*p != bg) {
                *p = (unsigned short)(((*p >> 1) & 0x7BEF) + half_bg);
            }
        }
    }
    render_release_ptr(sur2);
}

void SoftwareRenderer::fillrect(int xf, int yf, int xs, int ys, color_t color)
{
    const unsigned short col = to565(color);
    unsigned short *ptr;
    int x, y;

    if (xf < 0) {
        xs += xf;
        xf = 0;
    }
    if (yf < 0) {
        ys += yf;
        yf = 0;
    }
    if (xf + xs > MAXX) {
        xs = MAXX - xf;
    }
    if (yf + ys > MAXY) {
        ys = MAXY - yf;
    }
    ptr = render_get_ptr(sur2);
    if (!ptr || xs <= 0 || ys <= 0) {
        return;
    }
    for (y = yf; y < yf + ys; y++) {
        for (x = xf; x < xf + xs; x++) {
            ptr[y * MAXX + x] = col;
        }
    }
    render_release_ptr(sur2);
}

void SoftwareRenderer::showbox(int xf, int yf, int xs, int ys, color_t color)
{
    const unsigned short col = to565(color);
    unsigned short *ptr;
    int x, y, off;
    int xt, yt;

    ptr = render_get_ptr(sur2);
    if (ptr == NULL) {
        return;
    }

    xt = xf + xs;
    yt = yf + ys;

    for (y = yf; y <= yt; y++) {
        for (x = xf, off = y * MAXX + xf; x <= xt; x++, off++) {
            if (x != xf && x != xt && y != yf && y != yt) {
                continue;
            }
            ptr[off] = col;
        }
    }

    render_release_ptr(sur2);
}

// copy tile nr from offscreen to x,y at surface sur
int SoftwareRenderer::render_copytile(int nr, int x, int y, SURFACE sur, int mapcheck)
{
    unsigned short *from, *to;
    int left, top, w, h, yy, xx;
    int xs = 0, ys = 0, xe = 0, ye = 0;

    if (!mapcheck) {
        if (x < -31 || y < -31 || x >= MAXX || y >= MAXY) {
            return 0;
        }

        if (x < 0) {
            xs = -x;
            x = 0;
        }
        if (y < 0) {
            ys = -y;
            y = 0;
        }

        if (x + 32 >= MAXX) {
            xe = x - MAXX + 32;
        }
        if (y + 32 >= MAXY) {
            ye = y - MAXY + 32;
        }
    } else {
        if (x < -31 || y < client().layout.view_top - 30 || x >= MAXX || y >= MAXY) {
            return 0;
        }

        if (x < 0) {
            xs = -x;
            x = 0;
        }
        if (y < client().layout.view_top) {
            ys = -y + client().layout.view_top;
            y = client().layout.view_top;
        }

        if (x + 32 >= MAXX) {
            xe = x - MAXX + 32;
        }
        if (y + 32 >= MAXY) {
            ye = y - MAXY + 32;
        }
    }

    left = (nr % cache.cachex) * TILE + xs;
    top = (nr / cache.cachex) * TILE + ys;
    w = TILE - xe - xs;
    h = TILE - ye - ys;

    /* colour-keyed copy from the tile cache (was a DirectDraw BltFast
	   with DDBLTFAST_SRCCOLORKEY; same logic as the old DBBltFast) */
    from = cache.suro->mem + top * cache.MAXXOVER + left;
    to = sur->mem + y * MAXX + x;
    for (yy = 0; yy < h; yy++) {
        for (xx = 0; xx < w; xx++) {
            if (from[xx] != cache.background) {
                to[xx] = from[xx];
            }
        }
        from += cache.MAXXOVER;
        to += MAXX;
    }
    return 0;
}

void SoftwareRenderer::render_alphaeffect_magic_1(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    int rx, ry;
    unsigned short *dst, d;
    int x, y, dstx, dsty, e;
    int r, g, b, r1, g1, b1, e2;

    rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 2 * 32;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }

    rx += xoff;
    ry += yoff;

    dst = render_get_ptr(sur2);

    dstx = rx;
    dsty = ry;

    for (y = 0; y < 64; y++) {
        if (dsty + y < client().layout.view_top || dsty + y >= MAXY) {
            continue;
        }
        for (x = 0; x < 64; x++) {
            if (dstx + x < 0 || dstx + x >= MAXX) {
                continue;
            }

            d = dst[(dstx + x) + (dsty + y) * MAXX];

            r1 = (d & 0x7C00) >> 10;
            g1 = (d & 0x03E0) >> 5;
            b1 = (d & 0x001F);

            e = 32;
            if (x < 32) {
                e -= 32 - x;
            }
            if (x > 31) {
                e -= x - 31;
            }
            if (y < 16) {
                e -= 16 - y;
            }
            if (y > 55) {
                e -= (y - 55) * 2;
            }
            if (e < 0) {
                e = 0;
            }
            e /= max(1, str);

            e2 = 0;
            if (nr & 1) {
                e2 += e;
            }
            if (nr & 2) {
                e2 += e;
            }
            if (nr & 4) {
                e2 += e;
            }

            r = r1 - e2 / 2;
            if (r < 0) {
                r = 0;
            }
            g = g1 - e2 / 2;
            if (g < 0) {
                g = 0;
            }
            b = b1 - e2 / 2;
            if (b < 0) {
                b = 0;
            }

            if (nr & 1) {
                r = r + e;
                if (r > 31) {
                    r = 31;
                }
            }
            if (nr & 2) {
                g = g + e;
                if (g > 31) {
                    g = 31;
                }
            }
            if (nr & 4) {
                b = b + e;
                if (b > 31) {
                    b = 31;
                }
            }
            dst[(dstx + x) + (dsty + y) * MAXX] = (unsigned short)((r << 10) + (g << 5) + b);
        }
    }

    render_release_ptr(sur2);
}

void SoftwareRenderer::render_alphaeffect_magic_0(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    int rx, ry;
    unsigned short *dst, d;
    int x, y, dstx, dsty, e;
    int r, g, b, r1, g1, b1, e2;

    rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 2 * 32;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }

    rx += xoff;
    ry += yoff;

    dst = render_get_ptr(sur2);

    dstx = rx;
    dsty = ry;

    for (y = 0; y < 64; y++) {
        if (dsty + y < client().layout.view_top || dsty + y >= MAXY) {
            continue;
        }
        for (x = 0; x < 64; x++) {
            if (dstx + x < 0 || dstx + x >= MAXX) {
                continue;
            }

            d = dst[(dstx + x) + (dsty + y) * MAXX];

            r1 = (d & 0xF800) >> 11;
            g1 = (d & 0x07E0) >> 5;
            b1 = (d & 0x001F);

            e = 32;
            if (x < 32) {
                e -= 32 - x;
            }
            if (x > 31) {
                e -= x - 31;
            }
            if (y < 16) {
                e -= 16 - y;
            }
            if (y > 55) {
                e -= (y - 55) * 2;
            }
            if (e < 0) {
                e = 0;
            }
            e /= max(1, str);

            e2 = 0;
            if (nr & 1) {
                e2 += e;
            }
            if (nr & 2) {
                e2 += e;
            }
            if (nr & 4) {
                e2 += e;
            }

            r = r1 - e2 / 2;
            if (r < 0) {
                r = 0;
            }
            g = g1 - e2;
            if (g < 0) {
                g = 0;
            }
            b = b1 - e2 / 2;
            if (b < 0) {
                b = 0;
            }

            if (nr & 1) {
                r = r + e;
                if (r > 31) {
                    r = 31;
                }
            }
            if (nr & 2) {
                g = g + e * 2;
                if (g > 63) {
                    g = 63;
                }
            }
            if (nr & 4) {
                b = b + e;
                if (b > 31) {
                    b = 31;
                }
            }
            dst[(dstx + x) + (dsty + y) * MAXX] = (unsigned short)((r << 11) + (g << 5) + b);
        }
    }

    render_release_ptr(sur2);
}

void SoftwareRenderer::alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    if (RGBM == 1) {
        render_alphaeffect_magic_1(nr, str, xpos, ypos, xoff, yoff);
    } else {
        render_alphaeffect_magic_0(nr, str, xpos, ypos, xoff, yoff);
    }
}

void SoftwareRenderer::flip(void)
{
    app().platform->present(back_surf.mem, MAXX, MAXY);
}

/* Translate direct draw error code to human readable form. */

/* -------------
   Helper routines for render_load_bitmap
   ------------- */

color_t SoftwareRenderer::get_avgcol(int nr)
{
    return from565((unsigned short)cache.get_avgcol(nr));
}

void SoftwareRenderer::invalidate_cache(void)
{
    cache.invalidate_cache();
}

void SoftwareRenderer::init_sprites(void)
{
    /* the sprite files first (sprite_files.cpp; were conv_init/init_pnglib
       called before render_init_sprites) */
    files.open_files();
    cache.init();
}

void SoftwareRenderer::copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys, n, rx, ry;

    if (nr == 0) {
        return;
    }

    // image loaded?
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }

    xs = cache.sprtab[nr].xs;
    ys = cache.sprtab[nr].ys;
    cache.sprtab[nr].ticker = current_tick;

    rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - ys * 32;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }

    rx += xoff;
    ry += yoff;

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            n = cache.gettile(nr, effect, x, y, xs);
            if (n == (unsigned int)-1) {
                continue;
            }
            render_copytile(n, rx + x * 32, ry + y * 32, sur2, 1);
        }
    }
    if (cache.sprtab[nr].alpha) {
        display_alpha(cache.sprtab[nr].alpha, cache.sprtab[nr].alphacnt, rx, ry, effect);
    }
}

void SoftwareRenderer::copyspritex(int nr, int xpos, int ypos, int effect)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys, n;

    if (nr == 0) {
        return;
    }

    // image loaded?
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }

    xs = cache.sprtab[nr].xs;
    ys = cache.sprtab[nr].ys;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            n = cache.gettile(nr, effect, x, y, xs);
            if (n == (unsigned int)-1) {
                continue;
            }
            render_copytile(n, xpos + x * 32, ypos + y * 32, sur2, 0);
        }
    }
    if (cache.sprtab[nr].alpha) {
        display_alpha(cache.sprtab[nr].alpha, cache.sprtab[nr].alphacnt, xpos, ypos, effect);
    }
}

void SoftwareRenderer::savescreen(void)
{
    if (time(NULL) - savescreen_last < 10) {
        xlog(0, "One moment please, I'm counting my bits!");
        return;
    }

    savescreen_last = time(NULL);

    if (app().platform->copy_screenshot(back_surf.mem, MAXX, MAXY) != 0) {
        return;
    }

    xlog(2, "Placed screenshot in clipboard.");
}

void SoftwareRenderer::render_gputc(int xpos, int ypos, int font, int c)
{
    unsigned short *fptr, *tptr;
    int x, y, off, nr;

    if (c < 32 || c > 127) { /* the font holds 32..127; text is plain (signed) char, so bytes
                                above 127 arrive negative and read before the font image */
        return;
    }
    c -= 32;

    if (font < 0 || font > 3) {
        return;
    }
    nr = 700 + font;

    // image loaded?
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }

    off = c * 6;
    tptr = render_get_ptr(sur2);
    if (!tptr) {
        return;
    }
    tptr += xpos + ypos * MAXX;
    fptr = cache.sprtab[nr].image + off + 576;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < 9; y++) {
        for (x = 0; x < 6; x++, tptr++, fptr++) {
            if (*fptr != cache.background) {
                *tptr = *fptr;
            }
        }
        tptr += MAXX - 6;
        fptr += 576 - 6;
    }

    render_release_ptr(sur2);

    return;
}

void SoftwareRenderer::gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff)
{
    int rx, ry, len;

    len = strlen(text);

    rx = (xpos / 2) + (ypos / 2) + 32 - ((len * 5) / 2) + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - 64;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }

    rx += xoff;
    ry += yoff;

    while (*text) {
        if (rx < 0 || rx > MAXX - 7 || ry < 0 || ry > MAXY - 10) {
            return;
        }
        render_gputc(rx, ry, font, *text);
        text++;
        rx += 6;
    }
}

void SoftwareRenderer::put_char(int xpos, int ypos, char font, int c)
{
    unsigned short *fptr, *tptr;
    int x, y, off, nr;

    if (c < 32 || c > 127) { /* the font holds 32..127; text is plain (signed) char, so bytes
                                above 127 arrive negative and read before the font image */
        return;
    }
    c -= 32;

    if (font < 0 || font > 3) {
        return;
    }

    nr = 700 + font;

    // image loaded?
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }

    off = c * 6;
    tptr = render_get_ptr(sur2);
    if (!tptr) {
        return;
    }
    tptr += xpos + ypos * MAXX;
    fptr = cache.sprtab[nr].image + off + 576;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < 9; y++) {
        for (x = 0; x < 6; x++, tptr++, fptr++) {
            if (*fptr != cache.background) {
                *tptr = *fptr;
            }
        }
        tptr += MAXX - 6;
        fptr += 576 - 6;
    }

    render_release_ptr(sur2);

    return;
}

/* put_char in a style (TextStyle): each dot of the glyph is scale x scale pixels, in the font's colour or the
   glyph's shading (its brightest channel) in the chosen one, blended over what is there by alpha */
void SoftwareRenderer::styled_char(int xpos, int ypos, int font, int c, const TextStyle &style)
{
    unsigned short *fptr, *tptr;
    int x, y, sx, sy, nr, scale = style.scale < 1 ? 1 : min(style.scale, 8), alpha = max(0, min(255, style.alpha));

    if (c < 32 || c > 127 || font < 0 || font > 3 || !alpha) {
        return;
    }
    c -= 32;
    nr = 700 + font;
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }
    tptr = render_get_ptr(sur2);
    if (!tptr) {
        return;
    }
    fptr = cache.sprtab[nr].image + c * 6 + 576;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < 9; y++, fptr += 576 - 6) {
        for (x = 0; x < 6; x++, fptr++) {
            unsigned short src = *fptr;
            int r, g, b;

            if (src == cache.background) {
                continue;
            }
            r = (src >> 11) & 31, g = (src >> 5) & 63, b = src & 31;
            if (style.color != COL_FONT) { /* the shading, in the chosen colour (5/6/5 bits a channel) */
                int shade = max((r * 255) / 31, max((g * 255) / 63, (b * 255) / 31));

                r = ((int)((style.color >> 16) & 255) * shade / 255) >> 3;
                g = ((int)((style.color >> 8) & 255) * shade / 255) >> 2;
                b = ((int)(style.color & 255) * shade / 255) >> 3;
            }
            for (sy = 0; sy < scale; sy++) {
                for (sx = 0; sx < scale; sx++) {
                    int dx = xpos + x * scale + sx, dy = ypos + y * scale + sy;
                    unsigned short *d;

                    if (dx < 0 || dy < 0 || dx >= MAXX || dy >= MAXY) {
                        continue;
                    }
                    d = tptr + dx + dy * MAXX;
                    if (alpha < 255) {
                        int dr = (*d >> 11) & 31, dg = (*d >> 5) & 63, db = *d & 31;

                        *d = (unsigned short)((((dr * (255 - alpha) + r * alpha) / 255) << 11) |
                                              (((dg * (255 - alpha) + g * alpha) / 255) << 5) |
                                              ((db * (255 - alpha) + b * alpha) / 255));
                    } else {
                        *d = (unsigned short)((r << 11) | (g << 5) | b);
                    }
                }
            }
        }
    }
    render_release_ptr(sur2);
}

void SoftwareRenderer::puttext(int x, int y, int font, const char *text)
{
    while (*text) {
        put_char(x, y, (char)font, *text);
        text++;
        x += 6;
    }
}

int SoftwareRenderer::isvisible(void)
{
    /* memory surfaces can't be lost; only skip drawing while minimised */
    return app().platform->window_visible();
}

/* The world's view turns the map 45 degrees and squashes it 2:1: a tile east
   (x + 1) is one tile width right and half a height down, a tile north (y + 1)
   right and up. Each pixel of the box asks which tile lies there, so the box
   is full whatever the zoom; what is off the map is black. */
void SoftwareRenderer::show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom)
{
    unsigned short *dst;
    int x, y;

    dst = render_get_ptr(sur2);
    if (!dst) {
        return;
    }

    zoom = max(1, zoom);
    for (y = 0; y < h; y++) {
        if (sy + y < 0 || sy + y >= MAXY) {
            continue;
        }
        for (x = 0; x < w; x++) {
            int dx, dy, wx, wy;

            ui_iso_tile(x - w / 2, y - h / 2, zoom, &dx, &dy);
            wx = px + dx;
            wy = py + dy;

            if (sx + x < 0 || sx + x >= MAXX) {
                continue;
            }
            dst[(y + sy) * MAXX + sx + x] =
                    wx >= 0 && wx < 1024 && wy >= 0 && wy < 1024 ? to565(src[wy + wx * 1024]) : 0;
        }
    }
    render_release_ptr(sur2);
}

void SoftwareRenderer::display_alpha(unsigned char *alpha, int alphacnt, int xf, int yf, int effect)
{
    unsigned short *dst, val;
    int x, y, r1, g1, b1, r2, b2, g2, a1, a2, r, g, b, n, pos;

    dst = render_get_ptr(sur2);
    if (!dst) {
        return;
    }

    for (n = 0; n < alphacnt; n += 6) {
        x = alpha[n + 0];
        y = alpha[n + 1];
        r1 = alpha[n + 2];
        g1 = alpha[n + 3];
        b1 = alpha[n + 4];
        a1 = alpha[n + 5];
        a2 = 256 - a1;

        if (x + xf < 0 || x + xf >= MAXX || y + yf < 0 || y + yf >= MAXY) {
            continue; /* off the canvas (a sprite placed partly outside it) */
        }
        cache.do_rgb8_effect(&r1, &g1, &b1, effect);

        pos = x + xf + y * MAXX + yf * MAXX;
        val = dst[pos];

        if (RGBM == 0) {
            r2 = (val & RED) >> 8;
            g2 = (val & GREEN) >> 3;
            b2 = (val & BLUE) << 3;
        } else {
            r2 = (val & RED) >> 7;
            g2 = (val & GREEN) >> 2;
            b2 = (val & BLUE) << 3;
        }

        r = (r1 * a1 + r2 * a2) / 256;
        g = (g1 * a1 + g2 * a2) / 256;
        b = (b1 * a1 + b2 * a2) / 256;

        if (RGBM == 0) {
            dst[pos] = (unsigned short)(((r << 8) & RED) + ((g << 3) & GREEN) + ((b >> 3) & BLUE));
        } else {
            dst[pos] = (unsigned short)(((r << 7) & RED) + ((g << 2) & GREEN) + ((b >> 3) & BLUE));
        }
    }

    render_release_ptr(sur2);
}

// displays a png in RGBA 8 bit format (memory blocks, not the silly rows-concept)
void SoftwareRenderer::display_png(unsigned char *png, int xf, int yf, int xs, int ys)
{
    unsigned short *dst;
    int x, y, r1, g1, b1, r2, b2, g2, a1, a2, r, g, b;

    dst = render_get_ptr(sur2);
    if (!dst) {
        return;
    }

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            r1 = png[x * 4 + y * xs * 4 + 0];
            g1 = png[x * 4 + y * xs * 4 + 1];
            b1 = png[x * 4 + y * xs * 4 + 2];
            a1 = png[x * 4 + y * xs * 4 + 3];
            a2 = 256 - a1;

            if (RGBM == 0) {
                r2 = (dst[x + xf + y * MAXX + yf * MAXX] & RED) >> 8;
                g2 = (dst[x + xf + y * MAXX + yf * MAXX] & GREEN) >> 3;
                b2 = (dst[x + xf + y * MAXX + yf * MAXX] & BLUE) << 3;
            } else {
                r2 = (dst[x + xf + y * MAXX + yf * MAXX] & RED) >> 7;
                g2 = (dst[x + xf + y * MAXX + yf * MAXX] & GREEN) >> 2;
                b2 = (dst[x + xf + y * MAXX + yf * MAXX] & BLUE) << 3;
            }

            r = (r1 * a1 + r2 * a2) / 256;
            g = (g1 * a1 + g2 * a2) / 256;
            b = (b1 * a1 + b2 * a2) / 256;

            if (RGBM == 0) {
                dst[x + xf + y * MAXX + yf * MAXX] =
                        (unsigned short)(((r << 8) & RED) + ((g << 3) & GREEN) + ((b >> 3) & BLUE));
            } else {
                dst[x + xf + y * MAXX + yf * MAXX] =
                        (unsigned short)(((r << 7) & RED) + ((g << 2) & GREEN) + ((b >> 3) & BLUE));
            }
        }
    }

    render_release_ptr(sur2);
}

void SoftwareRenderer::invalidate_alpha(void)
{
    cache.invalidate_alpha();
}

void SoftwareRenderer::shadow_clear(void)
{
    if (!shadowmap) {
        shadowmap = (unsigned char *)calloc(MAXX, MAXY);
    } else {
        memset(shadowmap, 0, MAXX * MAXY);
    }
}

void SoftwareRenderer::shadow(int nr, int xpos, int ypos, int xoff, int yoff)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys, rx, ry, m, p, v, ok = 0, disp, swap = 0, n;
    unsigned short *dst, *src;

    if (nr == 0) {
        return;
    }

    if (nr >= 2000 && nr < 16336) {
        ok = 1;
        disp = 14;
    }
    if (nr > 17360) {
        ok = 1;
        disp = 14;
    }

    if (!ok) {
        return;
    }

    // image loaded?
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }

    xs = cache.sprtab[nr].xs;
    ys = cache.sprtab[nr].ys;
    cache.sprtab[nr].ticker = current_tick;

    rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + client().layout.view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + client().layout.view_y - ys * 32;
    if (xpos < 0 && (xpos & 3)) {
        ry--;
    }
    if (ypos < 0 && (ypos & 3)) {
        ry++;
    }

    rx += xoff;
    ry += yoff;

    ry += ys * 32 - disp;

    dst = render_get_ptr(sur2);
    if (!dst) {
        return;
    }

    src = cache.sprtab[nr].image;

    for (y = ry + ys * 8, m = 0; y > ry; y--, m += xs * 96) {
        for (x = rx; x < rx + xs * 32; x++, m++) {
            if (src[m] != (RED | BLUE)) {
                if (swap == 1) {
                    p = x + y * MAXX + (int)((x - rx) * 0.885) * MAXX;
                } else if (swap == 2) {
                    p = x + y * MAXX - (int)((x - rx) * 0.885) * MAXX;
                } else {
                    p = x + y * MAXX;
                }

                if (p >= (unsigned)(MAXX * MAXY)) {
                    continue;
                }
                if (shadowmap[p]) {
                    continue;
                }

                v = dst[p];
                v >>= 1;
                if (RGBM == 0) {
                    v &= (0x7800 | 0x03E0 | 0x000F);
                } else {
                    v &= (0x3C00 | 0x01E0 | 0x000F);
                }
                dst[p] = v;

                shadowmap[p] = 1;
            }
        }
    }

    if (cache.sprtab[nr].alpha) {
        for (n = 0; n < (unsigned)cache.sprtab[nr].alphacnt; n += 6) {
            x = cache.sprtab[nr].alpha[n + 0] + rx;
            y = ry + ys * 8 - (cache.sprtab[nr].alpha[n + 1] / 4);

            if (swap == 1) {
                p = x + y * MAXX + (int)((x - rx) * 0.885) * MAXX;
            } else if (swap == 2) {
                p = x + y * MAXX - (int)((x - rx) * 0.885) * MAXX;
            } else {
                p = x + y * MAXX;
            }

            if (p >= (unsigned)(MAXX * MAXY)) {
                continue;
            }
            if (shadowmap[p]) {
                continue;
            }

            v = dst[p];
            v >>= 1;
            if (RGBM == 0) {
                v &= (0x7800 | 0x03E0 | 0x000F);
            } else {
                v &= (0x3C00 | 0x01E0 | 0x000F);
            }
            dst[p] = v;

            shadowmap[p] = 1;
        }
    }

    render_release_ptr(sur2);
}

/*
   switch(nr) {
    case 106:  disp=12; ok=1; break;    // big pillar

    case 460:
    case 461:
    case 462:
    case 463:
    case 464:       disp=12; ok=1; break;    // big candle on

    case 594:
    case 595:  disp=12; ok=1; break;    // big street lamp

    case 792:  disp=12; ok=1; break;    // shrine

    case 946:  disp=12; ok=1; break;    // thick pillar

    case 968:  disp=8; ok=1; swap=2; break;  // iron bars
    case 976:  disp=22; ok=1; swap=1; break;  // iron bars
    case 978:  disp=22; ok=1; swap=1; break;  // iron bars with door

    case 997:  disp=30; ok=1; swap=1; break;  // iron door open
    case 998:  disp=8; ok=1; swap=2; break;  // iron door closed

    case 1102:
    case 1104:
    case 1106:
    case 1108:  disp=11; ok=1; break;    // golden candle on

    case 1026:
    case 1028:
    case 1030:
    case 1032:  disp=11; ok=1; break;    // blue candle on

    case 1112:  disp=10; ok=1; break;    // tree
    case 1114:  disp=10; ok=1; break;    // tree

    case 1154:      disp=8; ok=1; break;    // red flower
    case 1155:  disp=8; ok=1; break;    // small green plant
    case 1184:  disp=8; ok=1; break;    // red flower

    case 1160:  disp=12; ok=1; break;    // marble pillar

    case 1162:      disp=11; ok=1; break;    // golden candle off

    case 1166:      disp=11; ok=1; break;    // blue candle off

    case 1186:  disp=24; ok=1; swap=1; break;  // street sign
    case 1190:  disp=24; ok=1; swap=1; break;  // street sign
    case 1194:  disp=0; ok=1; swap=2; break;  // street sign
    case 1196:  disp=0; ok=1; swap=2; break;  // street sign

    case 1234:
    case 1235:  disp=8; ok=1; break;    // purple flower
    case 1236:  disp=8; ok=1; break;    // small green plant
    case 1238:  disp=12; ok=1; break;    // tree
    case 1240:  disp=12; ok=1; break;    // tree

    case 1625:  disp=12; ok=1; break;    // titan helmet

    case 16510:          // fire in pot
    case 16511:          // fire in pot
    case 16512:          // fire in pot
    case 16513:          // fire in pot
    case 16514:  disp=8; ok=1; break;    // fire in pot

    case 16969:  disp=8; ok=1; break;    // trashcan



   }
 */

/* fill the whole screen by repeating a w x h patch of sprite nr (at sx,sy
   in the sprite). For a seamless result the patch must be exactly one
   period of a repeating texture. shade 0..2 darkens by 0%, 25%, 50%
   (used as the setup screen backdrop) */
void SoftwareRenderer::tile_sprite(int nr, int sx, int sy, int w, int h, int shade)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, tx, ty, iw;

    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    img = cache.sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || w < 1 || h < 1) {
        return;
    }
    iw = cache.sprtab[nr].xs * 32;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < MAXY; y++) {
        ty = y % h;
        for (x = 0; x < MAXX; x++) {
            tx = x % w;
            v = img[(sy + ty) * iw + sx + tx];
            if (shade == 1) {
                v = (unsigned short)(((v >> 1) & 0x7BEF) + ((v >> 2) & 0x39E7)); /* 75% */
            } else if (shade == 2) {
                v = (unsigned short)((v >> 1) & 0x7BEF); /* 50% */
            }
            ptr[y * MAXX + x] = v;
        }
    }
    render_release_ptr(sur2);
}

/* fills the rectangle dx,dy,w,h with the part sx,sy,sw,sh of sprite nr,
   repeated as often as needed; the colour key (magenta) is left out */
void SoftwareRenderer::sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, iw;

    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    img = cache.sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || sw < 1 || sh < 1) {
        return;
    }
    iw = cache.sprtab[nr].xs * 32;
    cache.sprtab[nr].ticker = current_tick;

    for (y = max(0, dy); y < min(MAXY, dy + h); y++) {
        for (x = max(0, dx); x < min(MAXX, dx + w); x++) {
            v = img[(sy + (y - dy) % sh) * iw + sx + (x - dx) % sw];
            if (v != (unsigned short)(RED | BLUE)) {
                ptr[y * MAXX + x] = v;
            }
        }
    }
    render_release_ptr(sur2);
}

/* the gold lines are pieces of the frame sprite (1) */
void SoftwareRenderer::border_rect(Border border, int dx, int dy, int w, int h)
{
    static const int piece[5][4] = {
            {500, 0, 100, 2}, {500, 239, 100, 2}, {497, 20, 2, 100}, {798, 20, 2, 100}, {520, 226, 100, 1}};
    const int *p = piece[(int)border];

    sprite_rect(1, p[0], p[1], p[2], p[3], dx, dy, w, h);
}

/* the stone is cut from the frame sprite (1) at 505,5, 3 x 2 of its 90 x 102 repeat */
void SoftwareRenderer::stone_rect(Stone stone, int dx, int dy, int w, int h)
{
    if (stone == Stone::Navy) {
        sprite_rect_navy(1, 505, 5, 270, 204, dx, dy, w, h);
    } else {
        sprite_rect(1, 505, 5, 270, 204, dx, dy, w, h);
    }
}

/* render_sprite_rect for the frame's red stone, drawn in the frame's navy:
   the navy around the classic world view is the same stone, darker and
   blue (its blue level is the stone's red level less 2, at most 5 of 31);
   the frame has no unbroken piece of the navy as large as the stone's
   90 x 102 repeat, so it is made from the red */
void SoftwareRenderer::sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, iw;

    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    img = cache.sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || sw < 1 || sh < 1) {
        return;
    }
    iw = cache.sprtab[nr].xs * 32;
    cache.sprtab[nr].ticker = current_tick;

    for (y = max(0, dy); y < min(MAXY, dy + h); y++) {
        for (x = max(0, dx); x < min(MAXX, dx + w); x++) {
            v = img[(sy + (y - dy) % sh) * iw + sx + (x - dx) % sw];
            if (v != (unsigned short)(RED | BLUE)) {
                ptr[y * MAXX + x] = (unsigned short)min(5, max(0, (v >> 11) - 2));
            }
        }
    }
    render_release_ptr(sur2);
}

/* copyspritex at a whole-number scale (each pixel scale x scale, colour key
   left out); for the modern layout's larger portrait. Alpha parts of a
   sprite are not drawn scaled. */
void SoftwareRenderer::copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys;
    int n, tx, ty, dx, dy, left, top;
    unsigned short *from, v;

    if (scale <= 1) {
        copyspritex(nr, xpos, ypos, effect);
        return;
    }
    if (nr == 0) {
        return;
    }
    if (!cache.sprtab[nr].image) {
        cache.render_load_sprite(nr);
    }
    if (!cache.sprtab[nr].image) {
        return;
    }
    xs = cache.sprtab[nr].xs;
    ys = cache.sprtab[nr].ys;
    cache.sprtab[nr].ticker = current_tick;

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            n = cache.gettile(nr, effect, x, y, xs);
            if (n == -1) {
                continue;
            }
            left = (n % cache.cachex) * TILE;
            top = (n / cache.cachex) * TILE;
            for (ty = 0; ty < TILE; ty++) {
                from = cache.suro->mem + (top + ty) * cache.MAXXOVER + left;
                for (tx = 0; tx < TILE; tx++) {
                    v = from[tx];
                    if (v == cache.background) {
                        continue;
                    }
                    for (dy = 0; dy < scale; dy++) {
                        int py = ypos + (y * TILE + ty) * scale + dy;

                        if (py < 0 || py >= MAXY) {
                            continue;
                        }
                        for (dx = 0; dx < scale; dx++) {
                            int px = xpos + (x * TILE + tx) * scale + dx;

                            if (px >= 0 && px < MAXX) {
                                sur2->mem[py * MAXX + px] = v;
                            }
                        }
                    }
                }
            }
        }
    }
}

void Renderer::xputtext(int x, int y, int font, const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsprintf(buf, format, args);
    puttext(x, y, font, buf);
    va_end(args);
}

/* ---- what the game asks of the renderer besides drawing ---- */

int SoftwareRenderer::width(void)
{
    return MAXX;
}

int SoftwareRenderer::height(void)
{
    return MAXY;
}

const unsigned short *SoftwareRenderer::frame(void)
{
    return render_get_ptr(sur2);
}

void SoftwareRenderer::cycle_gamma(void)
{
    cache.gamma_level += 250;
    if (cache.gamma_level > 6000) {
        cache.gamma_level = 5000;
    }
    xlog(2, "Set gamma correction to %1.2f", cache.gamma_level / 5000.0);
    invalidate_cache();
}

void SoftwareRenderer::log_stats(void)
{
    xlog(2, "MAXX=%d, MAXY=%d, MAXXO=%d", MAXX, MAXY, cache.MAXXOVER);
    xlog(2, "R=%04X, G=%04X, B=%04X", RED, GREEN, BLUE);
    xlog(2, "RGBM=%d", RGBM);
    xlog(2, "cache.MAXCACHE=%d", cache.MAXCACHE);
    xlog(2, "Hit=%d, Miss=%d, Invis=%d", cache.render_cache_hit, cache.render_cache_miss, cache.invisible);
    xlog(2, "Ratio=%.2f%%", 100.0 / (cache.render_cache_hit + cache.render_cache_miss) * cache.render_cache_hit);
    xlog(2, "MaxMem=%dK, UsedMem=%dK", memory.maxmem >> 10, memory.usedmem >> 10);
    xlog(2, "MemBlocks=%d (T=%d,GC=%d)", memory.blockcnt, memory.blocktot, memory.blockgc);
    xlog(2, "MaxVid=%dK, UsedVid=%dK", (cache.maxvid * 32 * 32 * 2) >> 10, (cache.usedvid * 32 * 32 * 2) >> 10);
    xlog(2, "cache.cachex=%d, cache.cachey=%d, cache.MAXXOVER=%d", cache.cachex, cache.cachey, cache.MAXXOVER);
    xlog(2, "usedvidmemflag=%d", cache.usedvidmem);
    xlog(2, "cache.alphapix=%d, cache.fullpix=%d, ratio=%.2f", cache.alphapix, cache.fullpix,
         100.0 / (cache.alphapix + cache.fullpix + 1) * cache.alphapix);
}

void SoftwareRenderer::init_failure_text(int code, char *buf, int len)
{
    snprintf(buf, len,
             "Display init failed with code %d.\n"
             "Error=%s\n"
             "Client Version %d.%02d.%02d\n"
             "MAXX=%d, MAXY=%d\n"
             "R=%04X, G=%04X, B=%04X\n"
             "RGBM=%d\n"
             "cache.MAXCACHE=%d\n",
             -code, DDERR, VERSION >> 16, (VERSION >> 8) & 255, VERSION & 255, MAXX, MAXY, RED, GREEN, BLUE, RGBM,
             cache.MAXCACHE);
}
