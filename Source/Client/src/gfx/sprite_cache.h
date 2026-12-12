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
 * SpriteCache: the SoftwareRenderer's sprites as loaded (from the sprite
 * files, a single BMP or PNG file) and the tile cache, a 1024x2048 RGB565
 * surface of 32x32 tiles, each one sprite tile with one light/colour effect
 * baked in (sprite_cache.cpp). When the sprites use more memory than the
 * budget, free_2nd_cache drops the least recently used ones (the original's
 * rules). Its tables are read by the renderer's drawing code.
 */
#ifndef OPENMERC_SPRITE_CACHE_H
#define OPENMERC_SPRITE_CACHE_H

#include <stdio.h>
#include "gfx/sprite_files.h"
#include "core/client.h" /* MAXSPRITE */

struct memsurf {
    unsigned short *mem;
    int w, h; /* pitch == w */
};
typedef struct memsurf *SURFACE;

/* a surface's pixels (were DirectDraw locks: memory needs none) */
inline unsigned short *render_get_ptr(SURFACE sur)
{
    return sur ? sur->mem : nullptr;
}

inline int render_release_ptr(SURFACE sur)
{
    (void)sur;
    return 0;
}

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

/* sprite numbers come from the server (map tiles, items, characters, looks)
   and from tables; sprtab has MAXSPRITE entries, so every function taking
   a number checks it first */
inline int sprite_nr_ok(int nr)
{
    return nr >= 0 && nr < MAXSPRITE;
}

class SpriteCache {
  public:
    SpriteCache(SpriteMemory &memory, SpriteFiles &files) : memory(memory), files(files)
    {}

    void init(void); /* the tables and the memory budget (after the files are open) */
    void render_load_sprite(int nr);
    int gettile(unsigned int sprite, unsigned int effect, int x, int y, int xs); /* the cache tile, loading it */
    int get_avgcol(int nr);
    void invalidate_cache(void);
    void invalidate_alpha(void);
    void do_rgb8_effect(int *r1, int *g1, int *b1, int effect);

    /* the cache surface and its size in tiles */
    struct memsurf cache_surf = {};
    SURFACE suro = nullptr;
    int MAXCACHE = 0;
    int MAXXOVER = 0;
    int cachex = 0, cachey = 0;

    struct SpriteEntry *sprtab = nullptr;  /* every sprite, MAXSPRITE */
    struct CacheEntry *cachetab = nullptr; /* every cache tile, MAXCACHE */
    unsigned short background = 0;         /* the colour key */
    int gamma_level = 5000;

    /* the numbers F11 shows */
    int maxvid = 2 * 1024 * 1024;
    int usedvid = 0;
    int usedvidmem = 0;
    int alphapix = 0, fullpix = 0;
    int invisible = 0;
    int render_cache_hit = 0, render_cache_miss = 0;

  private:
    SpriteMemory &memory;
    SpriteFiles &files;
    void *load_buf = nullptr; /* load_file's buffer */
    int load_buf_size = 0;

    int render_set_background(int color);
    void *load_file(char *file);
    void *render_load_bitmap(char *name, int *xs, int *ys, SURFACE sur);
    void free_2nd_cache(void);
    unsigned short avgcolor(unsigned short *ptr, int xs, int ys);
    unsigned short do_effect(unsigned short val, int effect, int seed1, int seed2, int sprite);
    int tile2cache(int tile, int sprite, int xpos, int ypos, int xs, int effect);
    unsigned short *render_load_png(FILE *fp, int *xs, int *ys, unsigned char **alpha_ptr, int *alphacnt_ptr);
};

#endif
