/*
 * SoftwareRenderer: the Renderer that draws into memory, the original
 * client's drawing code (render.cpp): an RGB565 back buffer the size of the
 * canvas and the 1024x2048 sprite tile cache; flip() hands the frame to
 * app().platform->present().
 */
#ifndef OPENMERC_SOFTWARE_RENDERER_H
#define OPENMERC_SOFTWARE_RENDERER_H

#include "gfx/render.h"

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

    /* the finished frame, MAXX x MAXY RGB565 (the screen replay hashes it) */
    const unsigned short *frame(void);
};

#endif
