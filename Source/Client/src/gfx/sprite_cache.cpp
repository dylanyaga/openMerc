/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * SpriteCache (gfx/sprite_cache.h): the sprites as loaded and the tile
 * cache their tiles are drawn from, with the light/colour effects baked
 * in. Moved from render.cpp unchanged.
 */
#include "core/compat.h"
#include "app/app.h"
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <png.h>
#include "platform/platform.h"
#include "gfx/sprite_cache.h"
#include "gfx/render.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

#define TILE 32

int SpriteCache::render_set_background(int color)
{
    background = (unsigned short)color; /* transparent colour for render_copytile */

    return 0;
}

void *SpriteCache::load_file(char *file)
{
    int handle;
    int size;
    unsigned char *ptr;

    handle = open(file, O_RDONLY | O_BINARY);
    if (handle == -1) {
        return NULL;
    } // xlog(0,"File not found: %s",strerror(errno));
    size = lseek(handle, 0L, SEEK_END);
    lseek(handle, 0L, SEEK_SET);
    if (size > load_buf_size) {
        if (load_buf) {
            memory.xfree(load_buf);
        }
        load_buf_size = max(2 * 1024 * 2024, size);
        load_buf = memory.xmalloc(load_buf_size);
    }
    ptr = (unsigned char *)load_buf;
    if (!ptr) {
        xlog(0, "memory low");
        return NULL;
    }
    if (!read_all(handle, ptr, size)) {
        close(handle);
        xlog(0, "could not read %s", file);
        return NULL;
    }
    close(handle);

    return ptr;
}

/* Load a bitmap and return it's contents */

static unsigned int le16(const unsigned char *p)
{
    return p[0] | (p[1] << 8);
}

static unsigned int le32(const unsigned char *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned int)p[3] << 24);
}

/* Load an uncompressed 8/16/24/32-bit .bmp as RGB565 (replaces the GDI
   CreateDIBitmap/GetBitmapBits conversion to the 16-bit display format) */
void *SpriteCache::render_load_bitmap(char *name, int *xs, int *ys, SURFACE sur)
{
    unsigned char *ptr, *bits, *row, *pal;
    unsigned short *target;
    int w, h, bpp, comp, stride, x, y, topdown, ncol;
    unsigned int r, g, b, v;

    (void)sur;

    ptr = (unsigned char *)load_file(name);
    if (ptr == NULL) {
        return NULL;
    }
    if (ptr[0] != 'B' || ptr[1] != 'M') {
        xlog(0, "%s: not a bmp file", name);
        return NULL;
    }

    bits = ptr + le32(ptr + 10);
    w = (int)le32(ptr + 18);
    h = (int)le32(ptr + 22);
    bpp = le16(ptr + 28);
    comp = le32(ptr + 30);
    ncol = le32(ptr + 46);
    pal = ptr + 14 + le32(ptr + 14);
    topdown = h < 0;
    if (topdown) {
        h = -h;
    }
    if (w < 1 || h < 1 || (comp != 0 && !(comp == 3 && bpp == 16)) ||
        (bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32)) {
        xlog(0, "%s: unsupported bmp format (%d bpp, compression %d)", name, bpp, comp);
        return NULL;
    }
    if (bpp == 8 && ncol == 0) {
        ncol = 256;
    }

    *xs = w;
    *ys = h;
    stride = ((w * bpp + 31) / 32) * 4;
    target = (unsigned short *)memory.xmalloc(w * h * 2);

    for (y = 0; y < h; y++) {
        row = bits + (size_t)(topdown ? y : h - 1 - y) * stride;
        for (x = 0; x < w; x++) {
            switch (bpp) {
            case 8:
                v = row[x];
                b = pal[v * 4];
                g = pal[v * 4 + 1];
                r = pal[v * 4 + 2];
                break;
            case 16:
                v = le16(row + x * 2);
                if (comp == 3) /* 565 */
                {
                    target[y * w + x] = (unsigned short)v;
                    continue;
                }
                r = ((v >> 10) & 31) << 3; /* 555 */
                g = ((v >> 5) & 31) << 3;
                b = (v & 31) << 3;
                break;
            default: /* 24, 32 */
                b = row[x * (bpp / 8)];
                g = row[x * (bpp / 8) + 1];
                r = row[x * (bpp / 8) + 2];
                break;
            }
            target[y * w + x] = (unsigned short)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
    }

    return target;
}

/* ------------------
     sprite manager
   ------------------*/

// note:
// tiles in the upper left corner of the cache area will be destroyed by loading a new
// sprite

#define MAXEFFECT 1024

#define current_tick app().platform->ticks_ms()

void SpriteCache::free_2nd_cache(void)
{
    int n, m, old = 0, tmp, t;

    t = app().platform->ticks_ms();

    while (memory.usedmem + 256 * 1024 > memory.maxmem) {
        for (n = 0; n < MAXSPRITE; n++) {
            if (!sprtab[n].image) {
                continue;
            }
            if (!sprtab[n].ticker) {
                continue;
            }
            tmp = t - sprtab[n].ticker;
            if (tmp > old) {
                old = tmp;
            }
        }
        old -= old / 3;
        for (n = 0; n < MAXSPRITE; n++) {
            if (!sprtab[n].image) {
                continue;
            }
            if (!sprtab[n].ticker) {
                continue;
            }
            tmp = t - sprtab[n].ticker;

            if (tmp > old) {
                for (m = 0; m < MAXEFFECT * sprtab[n].xs * sprtab[n].ys; m++) {
                    tmp = sprtab[n].cache[m];
                    if (cachetab[tmp].sprite) {
                        usedvid--;
                        cachetab[tmp].sprite = 0;
                        cachetab[tmp].ticker = 0;
                        cachetab[tmp].effect = 0;
                        cachetab[tmp].visible = 0;
                    }
                }
                memory.xfree(sprtab[n].cache);
                memory.blockgc++;
                memory.xfree(sprtab[n].image);
                memory.blockgc++;

                if (sprtab[n].alpha) {
                    free(sprtab[n].alpha);
                }

                sprtab[n].image = NULL;
                sprtab[n].alpha = NULL;
                sprtab[n].alphacnt = 0;
                sprtab[n].ticker = 0;
                sprtab[n].avgcol = 0;
            }
        }
    }
}

unsigned short SpriteCache::avgcolor(unsigned short *ptr, int xs, int ys)
{
    int size = xs * ys, n;
    int r = 0, g = 0, b = 0, c = 0;

    for (n = 0; n < size; n++) {
        switch (RGBM) {
        case 0:
            if (ptr[n] != 0xf81f) {
                r += ((ptr[n] & 0xF800) >> 11);
                g += ((ptr[n] & 0x07E0) >> 5);
                b += (ptr[n] & 0x001F);
                c++;
            }
            break;
        case 1:
            if (ptr[n] != 0x7c1f) {
                r += ((ptr[n] & 0x7C00) >> 10);
                g += ((ptr[n] & 0x03E0) >> 5);
                b += (ptr[n] & 0x001F);
                c++;
            }
            break;
        case 2:
            if (ptr[n] != 0xf81f) {
                b += ((ptr[n] & 0x7C00) >> 10);
                g += ((ptr[n] & 0x03E0) >> 5);
                r += (ptr[n] & 0x001F);
                c++;
            }
            break;
        }
    }
    if (c) {
        r /= c;
        g /= c;
        b /= c;
    }

    switch (RGBM) {
    case 0:
        return (unsigned short)((r << 11) + (g << 5) + b);
    case 1:
        return (unsigned short)((r << 10) + (g << 5) + b);
    case 2:
        return (unsigned short)((b << 11) + (g << 5) + r);
    default:
        return 42;
    }
}

int SpriteCache::get_avgcol(int nr)
{
    if (!sprite_nr_ok(nr)) {
        return 0;
    }
    return sprtab[nr].avgcol;
}

void SpriteCache::render_load_sprite(int nr)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    int xs, ys, alphacnt = 0;
    unsigned short *optr = NULL;
    unsigned char *alpha = NULL;
    char buf[256 + 32]; /* app().data_dir (256) + "gfx/" + the number + the extension; was 80, overrun from a
                          folder app().data_dir longer than ~66 characters */
    FILE *fp;

    if (memory.usedmem > memory.maxmem) {
        free_2nd_cache();
    }

    if (!optr) // try to load from single png file
    {
        snprintf(buf, sizeof(buf), "%sgfx/%05d.png", app().data_dir, nr);
        fp = fopen(buf, "rb");
        if (fp) {
            optr = render_load_png(fp, &xs, &ys, &alpha, &alphacnt);
            fclose(fp);
        }
    }
    if (!optr) // try to load from pnglib
    {
        fp = files.pnglib(nr);
        if (fp) {
            optr = render_load_png(fp, &xs, &ys, &alpha, &alphacnt);
        }
    }
    if (!optr) // try to load from single bmp file
    {
        snprintf(buf, sizeof(buf), "%sgfx/%05d.bmp", app().data_dir, nr);
        optr = (unsigned short *)render_load_bitmap(buf, &xs, &ys, suro);
    }
    if (!optr) // try to load from bmplib
    {
        optr = (unsigned short *)files.gx00(nr, &xs, &ys);
    }
    if (!optr) // try the full-colour sprites the GPU renderer uses (the setup screen's backdrop is only there)
    {
        snprintf(buf, sizeof(buf), "%sgfx32/%05d.png", app().data_dir, nr);
        fp = fopen(buf, "rb");
        if (fp) {
            optr = render_load_png(fp, &xs, &ys, &alpha, &alphacnt);
            fclose(fp);
        }
    }
    if (!optr) // not found!
    {
        xlog(0, "Sprite %d is missing", nr);
        return;
    }

    sprtab[nr].image = optr;
    sprtab[nr].alpha = alpha;
    sprtab[nr].alphacnt = (unsigned short)alphacnt;
    sprtab[nr].xs = (unsigned char)(xs / TILE);
    sprtab[nr].ys = (unsigned char)(ys / TILE);
    sprtab[nr].avgcol = avgcolor(optr, xs, ys);

    sprtab[nr].cache = (unsigned short *)memory.xcalloc(MAXEFFECT * sizeof(short), sprtab[nr].xs * sprtab[nr].ys);
}

void SpriteCache::invalidate_cache(void)
{
    int n;

    for (n = 0; n < MAXCACHE; n++) {
        cachetab[n].ticker = 0;
        cachetab[n].sprite = 0;
        cachetab[n].effect = 0;
        cachetab[n].visible = 0;
    }
    usedvid = 0;
}

/* the cache's tables and memory budget (was the rest of render_init_sprites) */
void SpriteCache::init(void)
{
    {
        // Windows caps this at 2 GB for 32-bit programs, which the original
        // relied on: memory.maxmem is an int. On 64-bit the full RAM size is reported
        // and wrapped to a negative memory.maxmem, so free_2nd_cache() never finished.
        unsigned long long total = app().platform->total_ram();

        if (total > 0x7FFFFFFF) {
            total = 0x7FFFFFFF;
        }
        memory.maxmem = max(8192 * 1024, (int)(total - 8192 * 1024));
    }
    maxvid = MAXCACHE;

    if (!sprtab) {
        sprtab = (struct SpriteEntry *)memory.xcalloc(MAXSPRITE, sizeof(struct SpriteEntry));
    }
    if (!cachetab) {
        cachetab = (struct CacheEntry *)memory.xcalloc(MAXCACHE, sizeof(struct CacheEntry));
    }

    render_set_background(RED + BLUE);
}

#define LEFFECT (gamma_level - 4880) //120

#pragma argsused
unsigned short SpriteCache::do_effect(unsigned short val, int effect, int seed1, int seed2, int sprite)
{
    int r, g, b, invis = 0, tmp, grey = 0, infra = 0, water = 0, red = 0, green = 0;

    if (effect & 16) {
        effect -= 16;
        red = 1;
    } //red border
    if (effect & 32) {
        effect -= 32;
        green = 1;
    } //green border
    if (effect & 64) {
        effect -= 64;
        invis = 1;
    } //blackened out
    if (effect & 128) {
        effect -= 128;
        grey = 1;
    } //grey scale
    if (effect & 256) {
        effect -= 256;
        infra = 1;
    } //grey scale
    if (effect & 512) {
        effect -= 512;
        water = 1;
    } //grey scale

    switch (RGBM) {
    case 0:
        if (val != 0xf81f) {
            r = (val & 0xf800) >> 11;
            g = (val & 0x07e0) >> 5;
            b = (val & 0x001f);

            /* !!!!!!!!  color channel stuff
			   if (sprite>2000+30*1024) {
			   int r2=0,g2=0,b2=0;

			   r2+=r*300/256;
			   g2+=r*300/256;
			   b2+=r*300/256;

			   r2+=g*120/512;  // 224
			   g2+=g*50/512;  // 167
			   b2+=g*20/512;  // 144

			   r2+=b*256/256;
			   g2+=b*  0/256;
			   b2+=b*  0/256;

			                                r=r2;
			   g=g2*2;
			   b=b2;

			   if (r>31) r=31;
			   if (g>63) g=63;
			   if (b>31) b=31;

			   } !!!!!! */

            if (effect) {
                r = (r * LEFFECT) / (effect * effect + LEFFECT);
                g = (g * LEFFECT) / (effect * effect + LEFFECT);
                b = (b * LEFFECT) / (effect * effect + LEFFECT);
            }

            if (grey) {
                tmp = (r + (g / 2) + b) / 6;
                r = tmp;
                b = tmp;
                g = tmp * 2;
            }

            if (infra) {
                tmp = (r + (g / 2) + b) / 3;
                r = tmp;
                b = 0;
                g = 0;
            }

            if (water) {
                tmp = (r + (g / 2) + b) / 2;
                if (tmp > 31) {
                    tmp = 31;
                }
                r = (r + tmp) / 3;
                b = (b + tmp);
                if (b > 31) {
                    b = 31;
                }
                g = ((g + tmp) / 3) * 2;
            }

            if (gamma_level != 5000) {
                r = r * gamma_level / 5000;
                if (r > 31) {
                    r = 31;
                }
                g = g * gamma_level / 5000;
                if (g > 63) {
                    g = 63;
                }
                b = b * gamma_level / 5000;
                if (b > 31) {
                    b = 31;
                }
            }

            //if (red) { r+=15; if (r>31) r=31; }

            if (red) {
                r *= 2;
                if (r > 31) {
                    r = 31;
                }
                g *= 2;
                if (g > 63) {
                    g = 63;
                }
                b *= 2;
                if (b > 31) {
                    b = 31;
                }
            }

            if (green) {
                g += 31;
                if (g > 63) {
                    g = 63;
                }
            }

            if (invis) {
                r = g = b = 0;
            }

            return (unsigned short)((r << 11) + (g << 5) + b);
        } else {
            return val;
        }

    case 1:
        if (val != 0x7C1F) {
            r = (val & 0x7C00) >> 10;
            g = (val & 0x03E0) >> 5;
            b = (val & 0x001F);

            if (effect) {
                r = (r * LEFFECT) / (effect * effect + LEFFECT);
                g = (g * LEFFECT) / (effect * effect + LEFFECT);
                b = (b * LEFFECT) / (effect * effect + LEFFECT);
            }

            if (grey) {
                tmp = (r + g + b) / 6;
                r = tmp;
                b = tmp;
                g = tmp;
            }

            if (infra) {
                tmp = (r + g + b) / 3;
                r = tmp;
                b = 0;
                g = 0;
            }

            if (water) {
                tmp = (r + g + b) / 2;
                if (tmp > 31) {
                    tmp = 31;
                }
                r = (r + tmp) / 3;
                b = (b + tmp);
                if (b > 31) {
                    b = 31;
                }
                g = (g + tmp) / 3;
            }

            if (gamma_level != 5000) {
                r = r * gamma_level / 5000;
                if (r > 31) {
                    r = 31;
                }
                g = g * gamma_level / 5000;
                if (g > 31) {
                    g = 31;
                }
                b = b * gamma_level / 5000;
                if (b > 31) {
                    b = 31;
                }
            }

            if (red) {
                r += 15;
                if (r > 31) {
                    r = 31;
                }
            }
            if (green) {
                g += 15;
                if (g > 31) {
                    g = 31;
                }
            }

            if (invis) {
                r = g = b = 0;
            }

            return (unsigned short)((r << 10) + (g << 5) + b);
        } else {
            return val;
        }

    case 2:
        if (val != 0xf81f) {
            b = (val & 0xf800) >> 11;
            g = (val & 0x07e0) >> 5;
            r = (val & 0x001f);

            if (effect) {
                r = (r * LEFFECT) / (effect * effect + LEFFECT);
                g = (g * LEFFECT) / (effect * effect + LEFFECT);
                b = (b * LEFFECT) / (effect * effect + LEFFECT);
            }

            if (invis) {
                r = g = b = 0;
            }

            if (grey) {
                tmp = (r + (g / 2) + b) / 6;
                r = tmp;
                b = tmp;
                g = tmp * 2;
            }

            if (infra) {
                tmp = (r + (g / 2) + b) / 3;
                r = tmp;
                b = 0;
                g = 0;
            }

            if (water) {
                tmp = (r + g + b) / 2;
                if (tmp > 31) {
                    tmp = 31;
                }
                r = (r + tmp) / 3;
                b = (b + tmp);
                if (b > 31) {
                    b = 31;
                }
                g = (g + tmp) / 3;
            }

            if (gamma_level != 5000) {
                r = r * gamma_level / 5000;
                if (r > 31) {
                    r = 31;
                }
                g = g * gamma_level / 5000;
                if (g > 63) {
                    g = 63;
                }
                b = b * gamma_level / 5000;
                if (b > 31) {
                    b = 31;
                }
            }

            return (unsigned short)((b << 11) + (g << 5) + r);
        } else {
            return val;
        }

    default:
        return val;
    }
}

int SpriteCache::tile2cache(int tile, int sprite, int xpos, int ypos, int xs, int effect)
{
    int cx, cy, sx, sy, x, y, visible = 0;
    unsigned short *screen, *image;

    screen = render_get_ptr(suro);
    if (!screen) {
        return 0;
    }

    image = sprtab[sprite].image;

    cx = (tile % cachex) * TILE;
    cy = (tile / cachex) * TILE;

    sx = xpos * 32;
    sy = ypos * 32;

    screen += cx + cy * MAXXOVER;
    image += sx + sy * xs * 32;

    for (y = 0; y < 32; y++) {
        for (x = 0; x < 32; x++) {
            if ((*screen = do_effect(*image, effect, x, y, sprite)) != background) {
                visible = 1;
            }
            image++;
            screen++;
        }
        screen += MAXXOVER - 32;
        image += (xs - 1) * 32;
    }

    render_release_ptr(suro);

    return visible;
}

int SpriteCache::gettile(unsigned int sprite, unsigned int effect, int x, int y, int xs)
{
    int n, old = 0;
    unsigned int nr, oldrec = 0;

    nr = (sprite << 16) + x + y * xs;

    n = sprtab[sprite].cache[(x + y * xs) * MAXEFFECT + effect];
    if (cachetab[n].sprite == nr && cachetab[n].effect == effect) {
        cachetab[n].ticker = 0;
        render_cache_hit++;
        if (!cachetab[n].visible) {
            invisible++;
            return -1;
        }
        return n;
    }

    for (n = 0; n < MAXCACHE; n++) {
        if (cachetab[n].sprite == 0) {
            oldrec = 0x7fffffff;
            old = n;
        }
        if (cachetab[n].ticker > oldrec) {
            oldrec = cachetab[n].ticker;
            old = n;
        }
        cachetab[n].ticker++;
    }
    render_cache_miss++;

    if (oldrec == 0x7fffffff) {
        usedvid++;
    }

    cachetab[old].visible = tile2cache(old, sprite, x, y, xs, effect);
    cachetab[old].sprite = nr;
    cachetab[old].ticker = borland_random(1024) + 24;
    cachetab[old].effect = effect;
    sprtab[sprite].cache[(x + y * xs) * MAXEFFECT + effect] = (short)old;

    if (!cachetab[old].visible) {
        invisible++;
        return -1;
    }

    return old;
}

void SpriteCache::do_rgb8_effect(int *r1, int *g1, int *b1, int effect)
{
    int r, g, b, invis = 0, tmp, grey = 0, infra = 0, water = 0, red = 0, green = 0;

    if (effect & 16) {
        effect -= 16;
        red = 1;
    } //red border
    if (effect & 32) {
        effect -= 32;
        green = 1;
    } //green border
    if (effect & 64) {
        effect -= 64;
        invis = 1;
    } //blackened out
    if (effect & 128) {
        effect -= 128;
        grey = 1;
    } //grey scale
    if (effect & 256) {
        effect -= 256;
        infra = 1;
    } //infrared
    if (effect & 512) {
        effect -= 512;
        water = 1;
    } //under water

    r = *r1;
    g = *g1;
    b = *b1;

    if (effect) {
        r = (r * LEFFECT) / (effect * effect + LEFFECT);
        g = (g * LEFFECT) / (effect * effect + LEFFECT);
        b = (b * LEFFECT) / (effect * effect + LEFFECT);
    }

    if (grey) {
        tmp = (r + g + b) / 6;
        r = tmp;
        b = tmp;
        g = tmp;
    }

    if (infra) {
        tmp = (r + g + b) / 3;
        r = tmp;
        b = 0;
        g = 0;
    }

    if (water) {
        tmp = (r + g + b) / 2;
        if (tmp > 31) {
            tmp = 31;
        }
        r = (r + tmp) / 3;
        b = (b + tmp);
        if (b > 31) {
            b = 31;
        }
        g = (g + tmp) / 3;
    }

    if (gamma_level != 5000) {
        r = r * gamma_level / 5000;
        if (r > 255) {
            r = 255;
        }
        g = g * gamma_level / 5000;
        if (g > 255) {
            g = 255;
        }
        b = b * gamma_level / 5000;
        if (b > 255) {
            b = 255;
        }
    }

    //if (red) { r+=128; if (r>255) r=255; }
    if (red) {
        r *= 2;
        if (r > 255) {
            r = 255;
        }
        g *= 2;
        if (g > 255) {
            g = 255;
        }
        b *= 2;
        if (b > 255) {
            b = 255;
        }
    }
    if (green) {
        g += 128;
        if (g > 255) {
            g = 255;
        }
    }

    if (invis) {
        r = g = b = 0;
    }

    *r1 = r;
    *g1 = g;
    *b1 = b;
}

// reads a PNG file and transforms the data into a 16 bit RGB data (returned as ptr to memory block)
// the alpha information is stored in alpha_ptr & alphacnt_ptr in the format x,y,r,g,b,a for all
// pixels actually having alpha information.
// pixel with alpha!=255 (i.e. partially or fully transparent pixels) are marked as the transparent
// color in the 16 bit RGB data to allow blitting them with FastBLT.
// the alpha information may be used, but doesnt need to - it just looks better...
unsigned short *SpriteCache::render_load_png(FILE *fp, int *xs, int *ys, unsigned char **alpha_ptr, int *alphacnt_ptr)
{
    int x, y, n, m, alphacnt = 0, alphamax = 0, noalpha = 0, mul = 4, tmp, r, g, b, a;
    unsigned char **row, *alpha = NULL;
    unsigned short *bmp;
    png_structp png_ptr;
    png_infop info_ptr;
    png_infop end_info;

    png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) {
        xlog(0, "create read");
        return 0;
    }

    info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_read_struct(&png_ptr, (png_infopp)NULL, (png_infopp)NULL);
        xlog(0, "create info1");
        return 0;
    }

    end_info = png_create_info_struct(png_ptr);
    if (!end_info) {
        png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);
        xlog(0, "create info2");
        return 0;
    }

    png_init_io(png_ptr, fp);

    png_read_png(png_ptr, info_ptr, PNG_TRANSFORM_PACKING, NULL);

    row = png_get_rows(png_ptr, info_ptr);
    if (!row) {
        png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);
        xlog(0, "read row");
        return 0;
    }

    x = png_get_image_width(png_ptr, info_ptr);
    y = png_get_image_height(png_ptr, info_ptr);

    tmp = png_get_rowbytes(png_ptr, info_ptr);
    if (tmp == x * 3) {
        noalpha = 1;
        mul = 3;
    } else if (tmp != x * 4) {
        png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);
        xlog(0, "rowbytes!=x*4 (%d)", tmp);
        return 0;
    }
    if (png_get_bit_depth(png_ptr, info_ptr) != 8) {
        png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);
        xlog(0, "bit depth!=8");
        return 0;
    }
    if (png_get_channels(png_ptr, info_ptr) != mul) {
        png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);
        xlog(0, "channels!=mul");
        return 0;
    }

    bmp = (unsigned short *)memory.xmalloc(x * y * 2);

    for (n = 0; n < y; n++) {
        for (m = 0; m < x; m++) {
            if (noalpha) {
                if (row[n][m * mul] > 250 && row[n][m * mul + 1] < 5 && row[n][m * mul + 2] > 250) {
                    a = 0;
                } else {
                    a = 255;
                }
            } else {
                a = row[n][m * mul + 3];
            }

            // this gets the rgb info from the png and scales the colors to their original value. 3dsmax will mix the image
            // color and the background color AND supply alpha information, which is just plain wrong...
            if (a) {
                r = min(255, row[n][m * mul + 0] * 255 / a);
                g = min(255, row[n][m * mul + 1] * 255 / a);
                b = min(255, row[n][m * mul + 2] * 255 / a);
            } else {
                r = row[n][m * mul + 0];
                g = row[n][m * mul + 1];
                b = row[n][m * mul + 2];
            }

            if ((client().settings.do_alpha == 0 && a < 64) || (client().settings.do_alpha == 1 && a < 192) ||
                (client().settings.do_alpha == 2 && a < 255)) {
                bmp[m + n * x] = (unsigned short)(RED | BLUE);
            } else if (RGBM == 0) {
                bmp[m + n * x] = (unsigned short)(((r << 8) & RED) + ((g << 3) & GREEN) + ((b >> 3) & BLUE));
            } else {
                bmp[m + n * x] = (unsigned short)(((r << 7) & RED) + ((g << 2) & GREEN) + ((b >> 3) & BLUE));
            }

            if (!noalpha && ((client().settings.do_alpha == 1 && a > 63 && a < 192) ||
                             (client().settings.do_alpha == 2 && a != 0 && a != 255))) {
                if (alphacnt >= alphamax - 8) {
                    alphamax += 32;
                    alpha = (unsigned char *)realloc(alpha, alphamax);
                }
                *(unsigned char *)(alpha + alphacnt) = (unsigned char)m;
                alphacnt += 1;
                *(unsigned char *)(alpha + alphacnt) = (unsigned char)n;
                alphacnt += 1;
                *(unsigned char *)(alpha + alphacnt) = r;
                alphacnt += 1;
                *(unsigned char *)(alpha + alphacnt) = g;
                alphacnt += 1;
                *(unsigned char *)(alpha + alphacnt) = b;
                alphacnt += 1;
                *(unsigned char *)(alpha + alphacnt) = a;
                alphacnt += 1;

                alphapix++;
            } else {
                fullpix++;
            }
        }
    }

    if (alpha) {
        alpha = (unsigned char *)realloc(alpha, alphacnt);
    }

    png_destroy_read_struct(&png_ptr, &info_ptr, (png_infopp)NULL);

    *alpha_ptr = alpha;
    *alphacnt_ptr = alphacnt;
    *xs = x;
    *ys = y;

    return bmp;
}

void SpriteCache::invalidate_alpha(void)
{
    int n, tmp, m;

    for (n = 0; n < MAXSPRITE; n++) {
        if (!sprtab[n].image) {
            continue;
        }

        for (m = 0; m < MAXEFFECT * sprtab[n].xs * sprtab[n].ys; m++) {
            tmp = sprtab[n].cache[m];
            if (cachetab[tmp].sprite) {
                usedvid--;
                cachetab[tmp].sprite = 0;
                cachetab[tmp].ticker = 0;
                cachetab[tmp].effect = 0;
                cachetab[tmp].visible = 0;
            }
        }
        memory.xfree(sprtab[n].cache);
        memory.blockgc++;
        memory.xfree(sprtab[n].image);
        memory.blockgc++;

        if (sprtab[n].alpha) {
            free(sprtab[n].alpha);
        }

        sprtab[n].image = NULL;
        sprtab[n].alpha = NULL;
        sprtab[n].alphacnt = 0;
        sprtab[n].ticker = 0;
        sprtab[n].avgcol = 0;
    }
}
