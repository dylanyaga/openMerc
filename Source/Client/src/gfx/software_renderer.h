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
 * SoftwareRenderer: the Renderer that draws into memory, the original
 * client's drawing code: an RGB565 back buffer the size of the canvas, the
 * drawing, and as parts the 1024x2048 sprite tile cache (SpriteCache), the
 * counted allocations and the sprite files (gx00, pnglib) it loads from
 * (gfx/sprite_files.h); flip() hands the frame to app().platform->present().
 */
#ifndef OPENMERC_SOFTWARE_RENDERER_H
#define OPENMERC_SOFTWARE_RENDERER_H

#include <stdio.h>
#include "gfx/render.h"
#include "gfx/sprite_cache.h"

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
    void fillrect(int xf, int yf, int xs, int ys, color_t col) override;
    void dimrect(int xf, int yf, int xs, int ys, color_t bg) override;
    void showbox(int xf, int yf, int xs, int ys, color_t col) override;
    void showbar(int xf, int yf, int xs, int ys, color_t col) override;
    void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) override;
    void border_rect(Border border, int dx, int dy, int w, int h) override;
    void stone_rect(Stone stone, int dx, int dy, int w, int h) override;
    void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) override;
    void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) override;
    void copyspritex(int nr, int xpos, int ypos, int effect) override;
    void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) override;
    void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) override;
    void shadow_clear(void) override;
    void shadow(int nr, int xpos, int ypos, int xoff, int yoff) override;
    void show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom) override;
    color_t get_avgcol(int nr) override;
    void put_char(int xpos, int ypos, char font, int c) override;
    void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) override;
    void puttext(int x, int y, int font, const char *text) override;
    void styled_char(int x, int y, int font, int c, const TextStyle &style) override;
    int width(void) override;
    int height(void) override;
    float cycle_gamma(void) override;
    void log_stats(void) override;
    void init_failure_text(int code, char *buf, int len) override;

    /* the finished frame, width() x height() RGB565 (the screen replay hashes it) */
    const unsigned short *frame(void);

  private:
    void sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h);
    void render_clear(void);
    int render_copytile(int nr, int x, int y, SURFACE sur, int mapcheck);
    void render_alphaeffect_magic_1(int nr, int str, int xpos, int ypos, int xoff, int yoff);
    void render_alphaeffect_magic_0(int nr, int str, int xpos, int ypos, int xoff, int yoff);
    void render_gputc(int xpos, int ypos, int font, int c);
    void display_alpha(unsigned char *alpha, int alphacnt, int xf, int yf, int effect);
    void display_png(unsigned char *png, int xf, int yf, int xs, int ys);

    /* the drawing and the cache (render.cpp) */
    const char *DDERR = nullptr;
    int MAXX = 0, MAXY = 0;
    int MAXX1 = 0, MAXY1 = 0;
    struct memsurf back_surf = {};
    /* sur1 (was the visible surface) and sur2 (the back buffer) are the same
       memory now: the frame is copied to the screen by flip() */
    SURFACE sur1 = nullptr, sur2 = nullptr;
    unsigned char *shadowmap = nullptr;
    int savescreen_last = 0; /* when savescreen() last wrote a file */

    /* the parts: the counted allocations the cache budget is kept by and
       the sprite files (gfx/sprite_files.h), the sprite and tile cache */
    SpriteMemory memory;
    SpriteFiles files{memory};
    SpriteCache cache{memory, files}; /* gfx/sprite_cache.h */
};

#endif
