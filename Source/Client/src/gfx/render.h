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
 * What the game draws through: the Renderer interface (app().renderer).
 * SoftwareRenderer (gfx/software_renderer.h, render.cpp) draws every frame
 * into memory (RGB565) and hands it to the platform; a GPU renderer would be
 * a second implementation. Positions are canvas pixels; nr is a sprite
 * number, effect the light/colour effect the original encoded in it.
 */
#ifndef OPENMERC_RENDER_H
#define OPENMERC_RENDER_H

/* the pixel format, RGB565 (RGBM is the original's mode number for it):
   the game's colours are built from these masks */
inline constexpr int RED = 0xF800, GREEN = 0x07E0, BLUE = 0x001F;
inline constexpr int RGBM = 0;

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
    /* the minimap in the isometric view of the world (modern layout): the w x h box at sx/sy shows the 1024x1024
       map src (indexed y + x * 1024, like show_map) around tile px/py, a tile 2 * zoom pixels wide and zoom high */
    virtual void show_iso_map(const unsigned short *src, int px, int py, int sx, int sy, int w, int h, int zoom) = 0;
    virtual int get_avgcol(int nr) = 0;
    virtual void put_char(int xpos, int ypos, char font, int c) = 0;
    virtual void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) = 0;
    virtual void puttext(int x, int y, int font, const char *text) = 0;

    virtual int width(void) = 0; /* the canvas */
    virtual int height(void) = 0;
    virtual void cycle_gamma(void) = 0;                               /* F10: the next gamma step */
    virtual void log_stats(void) = 0;                                 /* F11: the renderer's numbers, to the chat */
    virtual void init_failure_text(int code, char *buf, int len) = 0; /* why init() returned code */

    /* puttext with printf formatting */
    void xputtext(int x, int y, int font, const char *format, ...) __attribute__((format(printf, 5, 6)));
};

#endif
