/*
 * What the game draws through: the Renderer interface (app().renderer).
 * SoftwareRenderer (gfx/software_renderer.h, render.cpp) draws every frame
 * into memory (RGB565) and hands it to the platform; a GPU renderer would be
 * a second implementation. Positions are canvas pixels; nr is a sprite
 * number, effect the light/colour effect the original encoded in it.
 */
#ifndef OPENMERC_RENDER_H
#define OPENMERC_RENDER_H

extern int MAXX, MAXY; /* the canvas (the frame drawn in memory) */

/* where the world is drawn: view_x/view_y place the isometric map (the old
   XPOS/YPOS), view_top is the first line of the world (the frame covers the
   lines above it) */
extern int view_x, view_y, view_top;

class Renderer {
  public:
    virtual ~Renderer() = default;

    virtual int init(int x, int y) = 0;
    virtual int resize(int w, int h, int integer_scale) = 0;
    virtual void deinit(void) = 0;
    virtual void init_sprites(void) = 0;
    virtual void invalidate_cache(void) = 0;
    virtual void invalidate_alpha(void) = 0;
    virtual int isvisible(void) = 0;
    virtual void flip(void) = 0;
    virtual void savescreen(void) = 0;
    virtual void fillrect(int xf, int yf, int xs, int ys, unsigned short col) = 0;
    virtual void dimrect(int xf, int yf, int xs, int ys, unsigned short bg) = 0;
    virtual void showbox(int xf, int yf, int xs, int ys, unsigned short col) = 0;
    virtual void showbar(int xf, int yf, int xs, int ys, unsigned short col) = 0;
    virtual void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) = 0;
    virtual void sprite_rect_navy(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) = 0;
    virtual void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) = 0;
    virtual void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) = 0;
    virtual void copyspritex(int nr, int xpos, int ypos, int effect) = 0;
    virtual void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) = 0;
    virtual void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) = 0;
    virtual void shadow_clear(void) = 0;
    virtual void shadow(int nr, int xpos, int ypos, int xoff, int yoff) = 0;
    virtual void show_map(unsigned short *src, int xo, int yo, int sx, int sy, int zoom) = 0;
    virtual int get_avgcol(int nr) = 0;
    virtual void put_char(int xpos, int ypos, char font, int c) = 0;
    virtual void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) = 0;
    virtual void puttext(int x, int y, int font, const char *text) = 0;

    /* puttext with printf formatting */
    void xputtext(int x, int y, int font, const char *format, ...) __attribute__((format(printf, 5, 6)));
};

#endif
