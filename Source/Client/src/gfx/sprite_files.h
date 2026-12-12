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
 * The SoftwareRenderer's parts that hold its sprite data (sprite_files.cpp):
 * SpriteMemory, the counted allocations the sprite cache keeps its memory
 * budget by, and SpriteFiles, the graphics files the sprites are read from
 * (gx00.idx/.dat, pnglib.idx/.dat in app().data_dir). A missing or corrupt
 * file ends the program with a message, as the original did.
 */
#ifndef OPENMERC_SPRITE_FILES_H
#define OPENMERC_SPRITE_FILES_H

#include <stdio.h>

/* blocks carry their size in front, so what is in use is known */
class SpriteMemory {
  public:
    void *xmalloc(int size); /* aborts when out of memory */
    void xfree(void *ptr);
    void *xcalloc(int size1, int size2);

    int maxmem = 16 * 1024 * 1024; /* the budget (set from the RAM size) */
    int usedmem = 0;
    int blockcnt = 0, blocktot = 0, blockgc = 0; /* blocks now, ever, freed by the cache */
};

/* gx00.idx: one sprite's size and its offset in gx00.dat */
struct GfxEntry {
    int xs, ys;
    int off;
};
static_assert(sizeof(struct GfxEntry) == 12, "struct GfxEntry must match the gx00.idx layout");

class SpriteFiles {
  public:
    explicit SpriteFiles(SpriteMemory &memory) : memory(memory)
    {}

    void open_files(void); /* both files' indexes (were conv_init and init_pnglib) */
    /* sprite nr from gx00 (RGB565, xs x ys), in counted memory; NULL if it has none */
    void *gx00(int nr, int *xs, int *ys);
    /* pnglib.dat positioned at sprite nr's PNG; NULL if it has none */
    FILE *pnglib(int nr);

  private:
    SpriteMemory &memory;
    struct GfxEntry *gfx = nullptr; /* gx00.idx */
    int hdat = 0;                   /* gx00.dat */
    FILE *fpng = nullptr;           /* pnglib.dat */
    int *idx = nullptr;             /* pnglib.idx */

    void open_gx00(void);
    void open_pnglib(void);
};

#endif
