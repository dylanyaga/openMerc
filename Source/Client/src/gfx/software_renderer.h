/*
 * SoftwareRenderer: the Renderer that draws into memory, the original
 * client's drawing code: an RGB565 back buffer the size of the canvas, the
 * 1024x2048 sprite tile cache (32x64 tiles of 32x32) and the sprite files
 * (gx00, pnglib) it loads from; flip() hands the frame to
 * app().platform->present(). render.cpp holds the drawing and the cache,
 * sprite_files.cpp the sprite files.
 */
#ifndef OPENMERC_SOFTWARE_RENDERER_H
#define OPENMERC_SOFTWARE_RENDERER_H

#include <stdio.h>
#include "gfx/render.h"

struct memsurf {
    unsigned short *mem;
    int w, h; /* pitch == w */
};
typedef struct memsurf *SURFACE;

/* one sprite: its image as loaded, and where its tiles are in the cache */
struct SpriteEntry {
    unsigned short *image; // null means not loaded
    unsigned char *alpha;  // null means no alpha information present
    unsigned short *cache;
    unsigned char xs; // in tiles
    unsigned char ys; // in tiles
    unsigned short alphacnt;
    unsigned int ticker;
    unsigned short avgcol;
};

/* one tile of the cache: which sprite tile with which effect */
struct CacheEntry {
    unsigned int sprite;
    unsigned int ticker;
    unsigned int effect;
    unsigned int visible;
};

/* gx00.idx: one sprite's size and its offset in gx00.dat */
struct GfxEntry {
    int xs, ys;
    int off;
};
static_assert(sizeof(struct GfxEntry) == 12, "struct GfxEntry must match the gx00.idx layout");

class SoftwareRenderer final : public Renderer {
  public:
    int init(int x, int y) override;
    int resize(int w, int h, int integer_scale) override;
    void deinit(void) override;
    void init_sprites(void) override;
    void invalidate_cache(void) override;
    void invalidate_alpha(void) override;
    int isvisible(void) override;
    void flip(void) override;
    void savescreen(void) override;
    void fillrect(int xf, int yf, int xs, int ys, unsigned short col) override;
    void dimrect(int xf, int yf, int xs, int ys, unsigned short bg) override;
    void showbox(int xf, int yf, int xs, int ys, unsigned short col) override;
    void showbar(int xf, int yf, int xs, int ys, unsigned short col) override;
    void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) override;
    void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) override;
    void copyspritex(int nr, int xpos, int ypos, int effect) override;
    void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) override;
    void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) override;
    void shadow_clear(void) override;
    void shadow(int nr, int xpos, int ypos, int xoff, int yoff) override;
    void show_map(unsigned short *src, int xo, int yo, int sx, int sy, int zoom) override;
    int get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) override;
    void puttext(int x, int y, int font, const char *text) override;
    int width(void) override;
    int height(void) override;
    void cycle_gamma(void) override;
    void log_stats(void) override;
    void init_failure_text(int code, char *buf, int len) override;

    /* the finished frame, width() x height() RGB565 (the screen replay hashes it) */
    const unsigned short *frame(void);

  private:
    void *xmalloc(int size);
    void xfree(void *ptr);
    void *xcalloc(int size1, int size2);
    void render_clear(void);
    unsigned short *render_get_ptr(SURFACE sur);
    int render_release_ptr(SURFACE sur);
    int render_set_background(int color);
    int render_copytile(int nr, int x, int y, SURFACE sur, int mapcheck);
    void render_alphaeffect_magic_1(int nr, int str, int xpos, int ypos, int xoff, int yoff);
    void render_alphaeffect_magic_0(int nr, int str, int xpos, int ypos, int xoff, int yoff);
    void *load_file(char *file);
    void *render_load_bitmap(char *name, int *xs, int *ys, SURFACE sur);
    void free_2nd_cache(void);
    unsigned short avgcolor(unsigned short *ptr, int xs, int ys);
    void render_load_sprite(int nr);
    unsigned short do_effect(unsigned short val, int effect, int seed1, int seed2, int sprite);
    int tile2cache(int tile, int sprite, int xpos, int ypos, int xs, int effect);
    int gettile(unsigned int sprite, unsigned int effect, int x, int y, int xs);
    void render_gputc(int xpos, int ypos, int font, int c);
    void do_rgb8_effect(int *r1, int *g1, int *b1, int effect);
    void display_alpha(unsigned char *alpha, int alphacnt, int xf, int yf, int effect);
    void display_png(unsigned char *png, int xf, int yf, int xs, int ys);
    unsigned short *render_load_png(FILE *fp, int *xs, int *ys, unsigned char **alpha_ptr, int *alphacnt_ptr);
    void conv_init(void);
    void *conv_load(int nr, int *xs, int *ys);
    int init_pnglib(void);
    FILE *load_pnglib(int nr);

    /* the drawing and the cache (render.cpp) */
    int maxmem = 16 * 1024 * 1024, maxvid = 2 * 1024 * 1024;
    int usedmem = 0, usedvid = 0;
    const char *DDERR = nullptr;
    int blockcnt = 0, blocktot = 0, blockgc = 0;
    int alphapix = 0, fullpix = 0;
    unsigned short background = 0;
    int invisible = 0;
    int MAXX = 0, MAXY = 0;
    int MAXX1 = 0, MAXY1 = 0;
    struct memsurf back_surf = {}, cache_surf = {};
    /* sur1 (was the visible surface) and sur2 (the back buffer) are the same
       memory now: the frame is copied to the screen by flip() */
    SURFACE sur1 = nullptr, sur2 = nullptr, suro = nullptr;
    int MAXCACHE = 0;
    int MAXXOVER = 0;
    int cachex = 0, cachey = 0;
    unsigned int total = 0, left = 0;
    int usedvidmem = 0; /* kept for the debug output (F11 statistics) */
    unsigned char *shadowmap = nullptr;
    void *load_buf = nullptr; /* load_file's buffer */
    int load_buf_size = 0;
    struct SpriteEntry *sprtab = nullptr;
    struct CacheEntry *cachetab = nullptr;
    int render_cache_hit = 0, render_cache_miss = 0;
    int gamma_level = 5000;
    int savescreen_last = 0; /* when savescreen() last wrote a file */

    /* the sprite files (sprite_files.cpp) */
    struct GfxEntry *gfx = nullptr; /* gx00.idx: each sprite's size and offset in gx00.dat */
    int gfxlen = 0;
    int hdat = 0;         /* gx00.dat */
    FILE *fpng = nullptr; /* pnglib.dat */
    int *idx = nullptr;   /* pnglib.idx */
};

#endif
