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

/* the drawing code, as free functions SoftwareRenderer calls (below) */
int render_init(int x, int y);
int render_resize(int w, int h, int integer_scale);
void render_deinit(void);
void render_init_sprites(void);
void render_invalidate_cache(void);
void render_invalidate_alpha(void);
int render_isvisible(void);
void render_flip(void);
void render_savescreen(void);
void render_fillrect(int xf, int yf, int xs, int ys, unsigned short col);
void render_dimrect(int xf, int yf, int xs, int ys, unsigned short bg);
void render_showbox(int xf, int yf, int xs, int ys, unsigned short col);
void render_showbar(int xf, int yf, int xs, int ys, unsigned short col);
void render_sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
void render_sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
void render_tile_sprite(int nr, int sx, int sy, int w, int h, int shade);
void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff);
void copyspritex(int nr, int xpos, int ypos, int effect);
void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale);
void render_alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff);
void render_shadow_clear(void);
void render_shadow(int nr, int xpos, int ypos, int xoff, int yoff);
void render_show_map(unsigned short *src, int xo, int yo, int sx, int sy, int zoom);
int get_avgcol(int nr);
void render_putc(int xpos, int ypos, char font, int c);
void render_gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff);
void render_puttext(int x, int y, int font, const char *text);
void render_gputc(int xpos, int ypos, int font, int c);

/*
 * Renderer. Everything is drawn into memory: the back buffer (sur1/sur2,
 * 800x600 RGB565) and the sprite tile cache (suro, 1024x2048 RGB565, i.e.
 * 32x64 tiles of 32x32). render_flip() hands the finished frame to the platform
 * layer once. This replaced DirectDraw surfaces, whose per-draw locks and
 * blits ran at ~1 fps under modern Windows' DirectDraw emulation.
 * The sur1/sur2/suro names and render_get_ptr()/render_release_ptr() are kept so the
 * drawing code is unchanged.
 */

int tricky_flag = 0;

int maxmem = 16 * 1024 * 1024, maxvid = 2 * 1024 * 1024;
int usedmem = 0, usedvid = 0;
const char *DDERR;

int blockcnt = 0, blocktot = 0, blockgc = 0;
int alphapix = 0, fullpix = 0;

unsigned short *render_load_png(FILE *fp, int *xs, int *ys, unsigned char **alpha_ptr, int *alphacnt_ptr);
void display_alpha(unsigned char *alpha, int alphacnt, int xf, int yf, int effect);
FILE *load_pnglib(int nr);

void init_xalloc(void)
{}

/* blocks carry their size in front, for the usedmem accounting the sprite
   cache uses (was HeapSize() on a Win32 heap) */
#define XHDR 16

void *xmalloc(int size)
{
    char *ptr;

    blockcnt++;
    blocktot++;

    ptr = (char *)malloc(size + XHDR);
    if (!ptr) {
        xlog(0, "out of memory (%d bytes)", size);
        abort(); /* the Win32 heap raised an exception here */
    }
    *(int *)ptr = size;
    usedmem += size + 16;

    return ptr + XHDR;
}

void xfree(void *ptr)
{
    char *p = (char *)ptr - XHDR;

    blockcnt--;
    usedmem -= *(int *)p + 16;

    free(p);
}

void *xcalloc(int size1, int size2)
{
    char *ptr;

    ptr = (char *)xmalloc(size1 * size2);
    memset(ptr, 0, size1 * size2);

    return ptr;
}

#define TILE 32
unsigned short background = 0;
int invisible = 0;

void one(void);
void two(void);
void three(void);
void four(void);
void five(void);

int MAXX, MAXY;
int MAXX1, MAXY1;
int view_x = 0, view_y = 440, view_top = 200; /* the classic interface's */
int RED, GREEN, BLUE;
int RGBM = -1;

struct memsurf {
    unsigned short *mem;
    int w, h; /* pitch == w */
};
typedef struct memsurf *SURFACE;

static struct memsurf back_surf, cache_surf;

/* sur1 (was the visible surface) and sur2 (the back buffer) are the same
   memory now: the frame is copied to the screen by render_flip() */
SURFACE sur1 = NULL, sur2 = NULL, suro = NULL;

#define CACHE_W 1024 /* largest sprite cache the original tried (vtab[0]) */
#define CACHE_H 2048

void *load_file(char *file);
void render_invalidate_cache(void);
unsigned short *render_get_ptr(SURFACE sur);
int render_release_ptr(SURFACE sur);
void render_flip(void);

int MAXCACHE;
int MAXXOVER;

int cachex, cachey;

unsigned int total, left;

void render_clear(void)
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

    ptr = render_get_ptr(suro);
    if (!ptr) {
        return;
    }
    if (ptr) {
        for (n = 0; n < MAXCACHE * 1024; n++) {
            ptr[n] = 0;
        }
    }
    render_release_ptr(suro);
}

int usedvidmem = 0; /* kept for the debug output (F11 statistics) */

int render_init(int x, int y)
{
    MAXX = MAXX1 = x;
    MAXY = MAXY1 = y;

    /* frames are always RGB565 in memory */
    RED = 0xF800;
    GREEN = 0x07E0;
    BLUE = 0x001F;
    RGBM = 0;

    back_surf.w = x;
    back_surf.h = y;
    back_surf.mem = (unsigned short *)calloc((size_t)x * y, sizeof(unsigned short));

    cache_surf.w = CACHE_W;
    cache_surf.h = CACHE_H;
    cache_surf.mem = (unsigned short *)calloc((size_t)CACHE_W * CACHE_H, sizeof(unsigned short));

    if (!back_surf.mem || !cache_surf.mem) {
        DDERR = "out of memory";
        return -1;
    }

    sur1 = sur2 = &back_surf;
    suro = &cache_surf;

    MAXXOVER = CACHE_W;
    cachex = CACHE_W / TILE;
    cachey = CACHE_H / TILE;
    MAXCACHE = min(65535, cachex * cachey);

    if (app().platform->video_init(x, y)) {
        DDERR = "could not create the game window";
        return -2;
    }

    render_clear();

    return 0;
}

static unsigned char *shadowmap;

/* a new canvas size (a layout change or a resized window): the frame
   buffer and the shadow map follow, the platform presents it at a
   whole-number scale (integer_scale) or stretched to fit */
int render_resize(int w, int h, int integer_scale)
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

void render_deinit(void)
{
    app().platform->video_deinit();
    sur1 = sur2 = suro = NULL;
    free(back_surf.mem);
    free(cache_surf.mem);
    back_surf.mem = NULL;
    cache_surf.mem = NULL;
}
unsigned short *render_get_ptr(SURFACE sur)
{
    return sur ? sur->mem : NULL;
}

int render_release_ptr(SURFACE sur)
{
    (void)sur;
    return 0;
}

void render_showbar(int xf, int yf, int xs, int ys, unsigned short col)
{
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
   what was drawn there (e.g. text) without touching the background */
void render_dimrect(int xf, int yf, int xs, int ys, unsigned short bg)
{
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

void render_fillrect(int xf, int yf, int xs, int ys, unsigned short col)
{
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

void render_showbox(int xf, int yf, int xs, int ys, unsigned short col)
{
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

int render_set_background(int color)
{
    background = (unsigned short)color; /* transparent colour for render_copytile */

    return 0;
}

// copy tile nr from offscreen to x,y at surface sur
int render_copytile(int nr, int x, int y, SURFACE sur, int mapcheck)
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
        if (x < -31 || y < view_top - 30 || x >= MAXX || y >= MAXY) {
            return 0;
        }

        if (x < 0) {
            xs = -x;
            x = 0;
        }
        if (y < view_top) {
            ys = -y + view_top;
            y = view_top;
        }

        if (x + 32 >= MAXX) {
            xe = x - MAXX + 32;
        }
        if (y + 32 >= MAXY) {
            ye = y - MAXY + 32;
        }
    }

    left = (nr % cachex) * TILE + xs;
    top = (nr / cachex) * TILE + ys;
    w = TILE - xe - xs;
    h = TILE - ye - ys;

    /* colour-keyed copy from the tile cache (was a DirectDraw BltFast
	   with DDBLTFAST_SRCCOLORKEY; same logic as the old DBBltFast) */
    from = suro->mem + top * MAXXOVER + left;
    to = sur->mem + y * MAXX + x;
    for (yy = 0; yy < h; yy++) {
        for (xx = 0; xx < w; xx++) {
            if (from[xx] != background) {
                to[xx] = from[xx];
            }
        }
        from += MAXXOVER;
        to += MAXX;
    }
    return 0;
}

void render_alphaeffect_magic_1(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    int rx, ry;
    unsigned short *dst, d;
    int x, y, dstx, dsty, e;
    int r, g, b, r1, g1, b1, e2;

    rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + view_x;
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + view_y - 2 * 32;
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
        if (dsty + y < view_top || dsty + y >= MAXY) {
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

void render_alphaeffect_magic_0(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    int rx, ry;
    unsigned short *dst, d;
    int x, y, dstx, dsty, e;
    int r, g, b, r1, g1, b1, e2;

    rx = (xpos / 2) + (ypos / 2) - (2 * 16) + 32 + view_x;
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + view_y - 2 * 32;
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
        if (dsty + y < view_top || dsty + y >= MAXY) {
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

void render_alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    if (RGBM == 1) {
        render_alphaeffect_magic_1(nr, str, xpos, ypos, xoff, yoff);
    } else {
        render_alphaeffect_magic_0(nr, str, xpos, ypos, xoff, yoff);
    }
}

void render_flip(void)
{
    app().platform->present(back_surf.mem, MAXX, MAXY);
}

/* Translate direct draw error code to human readable form. */

/* -------------
   Helper routines for render_load_bitmap
   ------------- */

static void *__mem = NULL;
static int __msize = 0;

void *load_file(char *file)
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
    if (size > __msize) {
        if (__mem) {
            xfree(__mem);
        }
        __msize = max(2 * 1024 * 2024, size);
        __mem = xmalloc(__msize);
    }
    ptr = (unsigned char *)__mem;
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
void *render_load_bitmap(char *name, int *xs, int *ys, SURFACE sur)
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
    target = (unsigned short *)xmalloc(w * h * 2);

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

struct sprtab {
    unsigned short *image; // null means not loaded
    unsigned char *alpha;  // null means no alpha information present
    unsigned short *cache;
    unsigned char xs; // in tiles
    unsigned char ys; // in tiles
    unsigned short alphacnt;
    unsigned int ticker;
    unsigned short avgcol;
};

struct cachetab {
    unsigned int sprite;
    unsigned int ticker;
    unsigned int effect;
    unsigned int visible;
};

static struct sprtab *sprtab = NULL;

/* sprite numbers come from the server (map tiles, items, characters, looks)
   and from tables; sprtab has MAXSPRITE entries, so every function taking
   a number checks it first */
static int sprite_nr_ok(int nr)
{
    return nr >= 0 && nr < MAXSPRITE;
}
static struct cachetab *cachetab = NULL;

int render_cache_hit = 0, render_cache_miss = 0;

void free_2nd_cache(void)
{
    int n, m, old = 0, tmp, t;

    t = app().platform->ticks_ms();

    while (usedmem + 256 * 1024 > maxmem) {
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
                xfree(sprtab[n].cache);
                blockgc++;
                xfree(sprtab[n].image);
                blockgc++;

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

unsigned short avgcolor(unsigned short *ptr, int xs, int ys)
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

int get_avgcol(int nr)
{
    if (!sprite_nr_ok(nr)) {
        return 0;
    }
    return sprtab[nr].avgcol;
}

void *conv_load(int nr, int *xs, int *ys);

extern char path[];

void render_load_sprite(int nr)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    int xs, ys, alphacnt = 0;
    unsigned short *optr = NULL;
    unsigned char *alpha = NULL;
    char buf[256 + 32]; /* path (256) + "gfx/" + the number + the extension; was 80, overrun from a
                          folder path longer than ~66 characters */
    FILE *fp;

    if (usedmem > maxmem) {
        free_2nd_cache();
    }

    if (!optr) // try to load from single png file
    {
        snprintf(buf, sizeof(buf), "%sgfx/%05d.png", path, nr);
        fp = fopen(buf, "rb");
        if (fp) {
            optr = render_load_png(fp, &xs, &ys, &alpha, &alphacnt);
            fclose(fp);
        }
    }
    if (!optr) // try to load from pnglib
    {
        fp = load_pnglib(nr);
        if (fp) {
            optr = render_load_png(fp, &xs, &ys, &alpha, &alphacnt);
        }
    }
    if (!optr) // try to load from single bmp file
    {
        snprintf(buf, sizeof(buf), "%sgfx/%05d.bmp", path, nr);
        optr = (unsigned short *)render_load_bitmap(buf, &xs, &ys, suro);
    }
    if (!optr) // try to load from bmplib
    {
        optr = (unsigned short *)conv_load(nr, &xs, &ys);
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

    sprtab[nr].cache = (unsigned short *)xcalloc(MAXEFFECT * sizeof(short), sprtab[nr].xs * sprtab[nr].ys);
}

void render_invalidate_cache(void)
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

void render_init_sprites(void)
{
    {
        // Windows caps this at 2 GB for 32-bit programs, which the original
        // relied on: maxmem is an int. On 64-bit the full RAM size is reported
        // and wrapped to a negative maxmem, so free_2nd_cache() never finished.
        unsigned long long total = app().platform->total_ram();

        if (total > 0x7FFFFFFF) {
            total = 0x7FFFFFFF;
        }
        maxmem = max(8192 * 1024, (int)(total - 8192 * 1024));
    }
    maxvid = MAXCACHE;

    if (!sprtab) {
        sprtab = (struct sprtab *)xcalloc(MAXSPRITE, sizeof(struct sprtab));
    }
    if (!cachetab) {
        cachetab = (struct cachetab *)xcalloc(MAXCACHE, sizeof(struct cachetab));
    }

    render_set_background(RED + BLUE);
}

#define LEFFECT (gamma_level - 4880) //120

int gamma_level = 5000;

#pragma argsused
unsigned short do_effect(unsigned short val, int effect, int seed1, int seed2, int sprite)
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

int tile2cache(int tile, int sprite, int xpos, int ypos, int xs, int effect)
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

int gettile(unsigned int sprite, unsigned int effect, int x, int y, int xs)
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
    cachetab[old].ticker = random(1024) + 24;
    cachetab[old].effect = effect;
    sprtab[sprite].cache[(x + y * xs) * MAXEFFECT + effect] = (short)old;

    if (!cachetab[old].visible) {
        invisible++;
        return -1;
    }

    return old;
}

void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys, n, rx, ry;

    if (nr == 0) {
        return;
    }

    // image loaded?
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }

    xs = sprtab[nr].xs;
    ys = sprtab[nr].ys;
    sprtab[nr].ticker = current_tick;

    rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + view_y - ys * 32;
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
            n = gettile(nr, effect, x, y, xs);
            if (n == (unsigned int)-1) {
                continue;
            }
            render_copytile(n, rx + x * 32, ry + y * 32, sur2, 1);
        }
    }
    if (sprtab[nr].alpha) {
        display_alpha(sprtab[nr].alpha, sprtab[nr].alphacnt, rx, ry, effect);
    }
}

void copyspritex(int nr, int xpos, int ypos, int effect)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned int x, y, xs, ys, n;

    if (nr == 0) {
        return;
    }

    // image loaded?
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }

    xs = sprtab[nr].xs;
    ys = sprtab[nr].ys;
    sprtab[nr].ticker = current_tick;

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            n = gettile(nr, effect, x, y, xs);
            if (n == (unsigned int)-1) {
                continue;
            }
            render_copytile(n, xpos + x * 32, ypos + y * 32, sur2, 0);
        }
    }
    if (sprtab[nr].alpha) {
        display_alpha(sprtab[nr].alpha, sprtab[nr].alphacnt, xpos, ypos, effect);
    }
}

void render_savescreen(void)
{
    static int lasttime = 0;

    if (time(NULL) - lasttime < 10) {
        xlog(0, "One moment please, I'm counting my bits!");
        return;
    }

    lasttime = time(NULL);

    if (app().platform->copy_screenshot(back_surf.mem, MAXX, MAXY) != 0) {
        return;
    }

    xlog(2, "Placed screenshot in clipboard.");
}

void render_gputc(int xpos, int ypos, int font, int c)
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
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }

    off = c * 6;
    tptr = render_get_ptr(sur2);
    if (!tptr) {
        return;
    }
    tptr += xpos + ypos * MAXX;
    fptr = sprtab[nr].image + off + 576;
    sprtab[nr].ticker = current_tick;

    for (y = 0; y < 9; y++) {
        for (x = 0; x < 6; x++, tptr++, fptr++) {
            if (*fptr != background) {
                *tptr = *fptr;
            }
        }
        tptr += MAXX - 6;
        fptr += 576 - 6;
    }

    render_release_ptr(sur2);

    return;
}

void render_gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff)
{
    int rx, ry, len;

    len = strlen(text);

    rx = (xpos / 2) + (ypos / 2) + 32 - ((len * 5) / 2) + view_x;
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + view_y - 64;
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

void render_putc(int xpos, int ypos, char font, int c)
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
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }

    off = c * 6;
    tptr = render_get_ptr(sur2);
    if (!tptr) {
        return;
    }
    tptr += xpos + ypos * MAXX;
    fptr = sprtab[nr].image + off + 576;
    sprtab[nr].ticker = current_tick;

    for (y = 0; y < 9; y++) {
        for (x = 0; x < 6; x++, tptr++, fptr++) {
            if (*fptr != background) {
                *tptr = *fptr;
            }
        }
        tptr += MAXX - 6;
        fptr += 576 - 6;
    }

    render_release_ptr(sur2);

    return;
}

void render_puttext(int x, int y, int font, const char *text)
{
    while (*text) {
        render_putc(x, y, (char)font, *text);
        text++;
        x += 6;
    }
}

int render_isvisible(void)
{
    /* memory surfaces can't be lost; only skip drawing while minimised */
    return app().platform->window_visible();
}

/* the 128x128 minimap from src (1024x1024, at xo/yo) to sx/sy, each map
   point zoom x zoom pixels */
void render_show_map(unsigned short *src, int xo, int yo, int sx, int sy, int zoom)
{
    unsigned short *dst;
    int x, y, d, s, z;

    dst = render_get_ptr(sur2);
    if (!dst) {
        return;
    }

    for (y = 0; y < 128 * zoom; y++) {
        d = (y + sy) * MAXX + sx;
        s = (y / zoom + yo) * 1024 + xo;
        for (x = 0; x < 128; x++) {
            for (z = 0; z < zoom; z++) {
                dst[d++] = src[s];
            }
            s++;
        }
    }
    render_release_ptr(sur2);
}

void do_rgb8_effect(int *r1, int *g1, int *b1, int effect)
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

void display_alpha(unsigned char *alpha, int alphacnt, int xf, int yf, int effect)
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
        do_rgb8_effect(&r1, &g1, &b1, effect);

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
void display_png(unsigned char *png, int xf, int yf, int xs, int ys)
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

// reads a PNG file and transforms the data into a 16 bit RGB data (returned as ptr to memory block)
// the alpha information is stored in alpha_ptr & alphacnt_ptr in the format x,y,r,g,b,a for all
// pixels actually having alpha information.
// pixel with alpha!=255 (i.e. partially or fully transparent pixels) are marked as the transparent
// color in the 16 bit RGB data to allow blitting them with FastBLT.
// the alpha information may be used, but doesnt need to - it just looks better...
unsigned short *render_load_png(FILE *fp, int *xs, int *ys, unsigned char **alpha_ptr, int *alphacnt_ptr)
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

    bmp = (unsigned short *)xmalloc(x * y * 2);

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

void render_invalidate_alpha(void)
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
        xfree(sprtab[n].cache);
        blockgc++;
        xfree(sprtab[n].image);
        blockgc++;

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

void render_shadow_clear(void)
{
    if (!shadowmap) {
        shadowmap = (unsigned char *)calloc(MAXX, MAXY);
    } else {
        memset(shadowmap, 0, MAXX * MAXY);
    }
}

void render_shadow(int nr, int xpos, int ypos, int xoff, int yoff)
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
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }

    xs = sprtab[nr].xs;
    ys = sprtab[nr].ys;
    sprtab[nr].ticker = current_tick;

    rx = (xpos / 2) + (ypos / 2) - (xs * 16) + 32 + view_x - ((TILEX - 34) / 2 * 32);
    if (xpos < 0 && (xpos & 1)) {
        rx--;
    }
    if (ypos < 0 && (ypos & 1)) {
        rx--;
    }
    ry = (xpos / 4) - (ypos / 4) + view_y - ys * 32;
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

    src = sprtab[nr].image;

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

    if (sprtab[nr].alpha) {
        for (n = 0; n < (unsigned)sprtab[nr].alphacnt; n += 6) {
            x = sprtab[nr].alpha[n + 0] + rx;
            y = ry + ys * 8 - (sprtab[nr].alpha[n + 1] / 4);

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
void render_tile_sprite(int nr, int sx, int sy, int w, int h, int shade)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, tx, ty, iw;

    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    img = sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || w < 1 || h < 1) {
        return;
    }
    iw = sprtab[nr].xs * 32;
    sprtab[nr].ticker = current_tick;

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
void render_sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, iw;

    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    img = sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || sw < 1 || sh < 1) {
        return;
    }
    iw = sprtab[nr].xs * 32;
    sprtab[nr].ticker = current_tick;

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

/* render_sprite_rect for the frame's red stone, drawn in the frame's navy:
   the navy around the classic world view is the same stone, darker and
   blue (its blue level is the stone's red level less 2, at most 5 of 31);
   the frame has no unbroken piece of the navy as large as the stone's
   90 x 102 repeat, so it is made from the red */
void render_sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    if (!sprite_nr_ok(nr)) {
        return;
    }
    unsigned short *ptr, *img, v;
    int x, y, iw;

    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    img = sprtab[nr].image;
    ptr = render_get_ptr(sur2);
    if (!img || !ptr || sw < 1 || sh < 1) {
        return;
    }
    iw = sprtab[nr].xs * 32;
    sprtab[nr].ticker = current_tick;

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
void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale)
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
    if (!sprtab[nr].image) {
        render_load_sprite(nr);
    }
    if (!sprtab[nr].image) {
        return;
    }
    xs = sprtab[nr].xs;
    ys = sprtab[nr].ys;
    sprtab[nr].ticker = current_tick;

    for (y = 0; y < ys; y++) {
        for (x = 0; x < xs; x++) {
            n = gettile(nr, effect, x, y, xs);
            if (n == -1) {
                continue;
            }
            left = (n % cachex) * TILE;
            top = (n / cachex) * TILE;
            for (ty = 0; ty < TILE; ty++) {
                from = suro->mem + (top + ty) * MAXXOVER + left;
                for (tx = 0; tx < TILE; tx++) {
                    v = from[tx];
                    if (v == background) {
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

/* ---- SoftwareRenderer (gfx/software_renderer.h) ---- */

int SoftwareRenderer::init(int x, int y)
{
    return ::render_init(x, y);
}

int SoftwareRenderer::resize(int w, int h, int integer_scale)
{
    return ::render_resize(w, h, integer_scale);
}

void SoftwareRenderer::deinit(void)
{
    ::render_deinit();
}

void SoftwareRenderer::init_sprites(void)
{
    ::render_init_sprites();
}

void SoftwareRenderer::invalidate_cache(void)
{
    ::render_invalidate_cache();
}

void SoftwareRenderer::invalidate_alpha(void)
{
    ::render_invalidate_alpha();
}

int SoftwareRenderer::isvisible(void)
{
    return ::render_isvisible();
}

void SoftwareRenderer::flip(void)
{
    ::render_flip();
}

void SoftwareRenderer::savescreen(void)
{
    ::render_savescreen();
}

void SoftwareRenderer::fillrect(int xf, int yf, int xs, int ys, unsigned short col)
{
    ::render_fillrect(xf, yf, xs, ys, col);
}

void SoftwareRenderer::dimrect(int xf, int yf, int xs, int ys, unsigned short bg)
{
    ::render_dimrect(xf, yf, xs, ys, bg);
}

void SoftwareRenderer::showbox(int xf, int yf, int xs, int ys, unsigned short col)
{
    ::render_showbox(xf, yf, xs, ys, col);
}

void SoftwareRenderer::showbar(int xf, int yf, int xs, int ys, unsigned short col)
{
    ::render_showbar(xf, yf, xs, ys, col);
}

void SoftwareRenderer::sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    ::render_sprite_rect(nr, sx, sy, sw, sh, dx, dy, w, h);
}

void SoftwareRenderer::sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h)
{
    ::render_sprite_rect_navy(nr, sx, sy, sw, sh, dx, dy, w, h);
}

void SoftwareRenderer::tile_sprite(int nr, int sx, int sy, int w, int h, int shade)
{
    ::render_tile_sprite(nr, sx, sy, w, h, shade);
}

void SoftwareRenderer::copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff)
{
    ::copysprite(nr, effect, xpos, ypos, xoff, yoff);
}

void SoftwareRenderer::copyspritex(int nr, int xpos, int ypos, int effect)
{
    ::copyspritex(nr, xpos, ypos, effect);
}

void SoftwareRenderer::copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale)
{
    ::copyspritex_scaled(nr, xpos, ypos, effect, scale);
}

void SoftwareRenderer::alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff)
{
    ::render_alphaeffect_magic(nr, str, xpos, ypos, xoff, yoff);
}

void SoftwareRenderer::shadow_clear(void)
{
    ::render_shadow_clear();
}

void SoftwareRenderer::shadow(int nr, int xpos, int ypos, int xoff, int yoff)
{
    ::render_shadow(nr, xpos, ypos, xoff, yoff);
}

void SoftwareRenderer::show_map(unsigned short *src, int xo, int yo, int sx, int sy, int zoom)
{
    ::render_show_map(src, xo, yo, sx, sy, zoom);
}

int SoftwareRenderer::get_avgcol(int nr)
{
    return ::get_avgcol(nr);
}

void SoftwareRenderer::put_char(int xpos, int ypos, char font, int c)
{
    ::render_putc(xpos, ypos, font, c);
}

void SoftwareRenderer::gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff)
{
    ::render_gputtext(xpos, ypos, font, text, xoff, yoff);
}

void SoftwareRenderer::puttext(int x, int y, int font, const char *text)
{
    ::render_puttext(x, y, font, text);
}

const unsigned short *SoftwareRenderer::frame(void)
{
    return render_get_ptr(sur2);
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
