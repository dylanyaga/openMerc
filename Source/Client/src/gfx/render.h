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

#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>

/* a colour the game asks for: 0xRRGGBB, 8 bits a channel (opaque). The renderer
   turns it into its own pixel format. */
using color_t = uint32_t;
constexpr color_t rgb(int r, int g, int b)
{
    return (color_t)(((r & 255) << 16) | ((g & 255) << 8) | (b & 255));
}
/* a colour given as 5/6/5 bit channels (the art's old precision), widened by
   bit replication so that 565 -> color_t -> 565 is exact */
constexpr color_t rgb565(int r5, int g6, int b5)
{
    return rgb((r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2));
}
/* the same from a finished 565 pixel */
constexpr color_t from565(unsigned short p)
{
    return rgb565((p >> 11) & 31, (p >> 5) & 63, p & 31);
}
constexpr color_t COL_BLACK = 0, COL_RED = rgb(255, 0, 0), COL_GREEN = rgb(0, 255, 0), COL_BLUE = rgb(0, 0, 255),
                  COL_YELLOW = rgb(255, 255, 0);

/* the software renderer's pixel format, RGB565 (RGBM is the original's mode number for it) */
inline constexpr int RED = 0xF800, GREEN = 0x07E0, BLUE = 0x001F;
inline constexpr int RGBM = 0;

/* the stone the interface is made of: the panels and the chat are red, the
   backgrounds (the side columns, the setup screen's box) navy */
enum class Stone {
    Red,
    Navy
};

/* the gold lines of the interface's frames: the top and bottom edges (2 high),
   the left and right edges (2 wide), and the thin divider (1 high) */
enum class Border {
    Top,
    Bottom,
    Left,
    Right,
    Divider
};

/* how text is drawn by styled_text: the colour (COL_FONT = the font's own), the size (a whole number: each dot of
   the 6 x 9 glyphs becomes scale x scale) and the opacity (0 = nothing, 255 = solid). A chosen colour is the glyph's
   shading in that colour: the font's black outline stays black. */
constexpr color_t COL_FONT = 0x1000000;
struct TextStyle {
    color_t color = COL_FONT;
    int scale = 1;
    int alpha = 255;
};

/* the weathers over the world */
enum class Weather {
    Fog,
    Clouds,     /* their shadows on the ground */
    Puddles,    /* on the ground: more wetness makes larger ones that join */
    Rain,       /* the falling drops */
    RainRings,  /* where they land: on the ground */
    Snow,       /* the falling flakes */
    SnowGround, /* on the ground: patches at first, then a white blanket */
    Embers,     /* burning ash rising */
    Glints      /* diamond dust in the air */
};
/* each TILEX * TILEY values, row after row */
struct WeatherGrid {
    const unsigned char *amount;    /* 0..255 of it over the tile */
    const unsigned char *light;     /* the tile's light level, 0 bright .. 15 dark: it is as dark as what it lies on */
    const unsigned char *sheltered; /* 255 = it does not reach this tile (indoors, out of sight), else 0 */
};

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
    virtual void fillrect(int xf, int yf, int xs, int ys, color_t col) = 0;
    virtual void dimrect(int xf, int yf, int xs, int ys, color_t bg) = 0;
    virtual void showbox(int xf, int yf, int xs, int ys, color_t col) = 0;
    virtual void showbar(int xf, int yf, int xs, int ys, color_t col) = 0;
    virtual void sprite_rect(int nr, int sx, int sy, int sw, int sh, int dx, int dy, int w, int h) = 0;
    /* the box dx,dy,w,h filled with the repeating gold line piece */
    virtual void border_rect(Border border, int dx, int dy, int w, int h) = 0;
    /* the box dx,dy,w,h filled with the repeating stone */
    virtual void stone_rect(Stone stone, int dx, int dy, int w, int h) = 0;
    virtual void tile_sprite(int nr, int sx, int sy, int w, int h, int shade) = 0;
    virtual void copysprite(int nr, int effect, int xpos, int ypos, int xoff, int yoff) = 0;
    /* a floor tile's sprite with the light level (0..15) at the corners of its diamond (left, top, bottom, right as
       the tile grid lies: grid corners (x,y), (x,y+1), (x+1,y), (x+1,y+1)); the GPU renderer blends the light across
       the tile, the others draw it flat with the effect's own light as copysprite does */
    /* what the next copysprite()s look like: alpha 1..255 (0 = opaque) and a colour 0xRRGGBB their sprite is multiplied
       by (0 = none); (0, 0) puts it back. Only the GPU renderer does anything with it. */
    virtual void sprite_look(int alpha, unsigned int tint)
    {
        (void)alpha;
        (void)tint;
    }
    virtual void copysprite_lit(int nr, int effect, int xpos, int ypos, int xoff, int yoff,
                                const unsigned char corner[4])
    {
        (void)corner;
        copysprite(nr, effect, xpos, ypos, xoff, yoff);
    }
    virtual void copyspritex(int nr, int xpos, int ypos, int effect) = 0;
    virtual void copyspritex_scaled(int nr, int xpos, int ypos, int effect, int scale) = 0;
    virtual void alphaeffect_magic(int nr, int str, int xpos, int ypos, int xoff, int yoff) = 0;
    /* the pictures spells draw round a character (Common/spell_visuals.h): only the renderers that say so get
       them (the others keep the plain glow); the kind, its age in sixteenths of a tick, behind (front false) or
       in front of the character */
    virtual bool spell_visuals(void) const
    {
        return false;
    }
    virtual void spell_visual(int kind, int age16, bool front, int xpos, int ypos, int xoff, int yoff, int body)
    {
        (void)kind, (void)age16, (void)front, (void)xpos, (void)ypos, (void)xoff, (void)yoff;
    }
    virtual void shadow_clear(void) = 0;
    virtual void shadow(int nr, int xpos, int ypos, int xoff, int yoff) = 0;
    /* the minimap in the isometric view of the world: the w x h box at sx/sy shows the 1024x1024
       map src (indexed y + x * 1024) around tile px/py, a tile 2 * zoom pixels wide and zoom high */
    virtual void show_iso_map(const color_t *src, int px, int py, int sx, int sy, int w, int h, int zoom) = 0;
    virtual color_t get_avgcol(int nr) = 0; /* the sprite's average colour, 0 = none */
    virtual void put_char(int xpos, int ypos, char font, int c) = 0;
    virtual void gputtext(int xpos, int ypos, int font, const char *text, int xoff, int yoff) = 0;
    virtual void puttext(int x, int y, int font, const char *text) = 0;
    /* a glyph (and a line of them) in a style; font as for put_char */
    virtual void styled_char(int x, int y, int font, int c, const TextStyle &style) = 0;
    void styled_text(int x, int y, int font, const TextStyle &style, const char *text)
    {
        for (; *text; text++) {
            styled_char(x, y, font, *text, style);
            x += 6 * (style.scale < 1 ? 1 : style.scale);
        }
    }
    void xstyled_text(int x, int y, int font, const TextStyle &style, const char *format, ...)
            __attribute__((format(printf, 6, 7)))
    {
        va_list args;
        char buf[1024];

        va_start(args, format);
        vsnprintf(buf, sizeof buf, format, args);
        va_end(args);
        styled_text(x, y, font, style, buf);
    }
    /* the world drawn from here on is scaled by zoom about the canvas point cx,cy (until the next call; 1 = as
       is). Only the GPU renderer does it: can_zoom() says whether a renderer does. */
    virtual bool can_zoom() const
    {
        return false;
    }
    virtual void world_zoom(float zoom, int cx, int cy)
    {
        (void)zoom;
        (void)cx;
        (void)cy;
    }
    /* the wind over the world (the server's: a direction in degrees, 0 = toward +x of the map, and a strength 0..100):
       the clouds drift with it, rain and snow lean with it. Only the GPU renderer uses it. */
    virtual void wind(int direction, int strength)
    {
        (void)direction;
        (void)strength;
    }
    /* a weather over what is drawn so far (the ones that lie on the ground before the objects, the others last): how
       much of it there is over each tile of the window, as a grid. xoff, yoff: the world's offset as copysprite's.
       Only the GPU renderer draws it. */
    virtual void weather(Weather what, const WeatherGrid &grid, int xoff, int yoff)
    {
        (void)what;
        (void)grid;
        (void)xoff;
        (void)yoff;
    }
    /* the reflection of a character's sprite in the puddles below it: like copysprite, drawn upside down under
       the feet and only where the ground is a puddle; wet (1..255) is the wetness at its tile. Only the GPU
       renderer draws it. */
    virtual void reflect(int nr, int effect, int xpos, int ypos, int xoff, int yoff, int wet)
    {
        (void)nr;
        (void)effect;
        (void)xpos;
        (void)ypos;
        (void)xoff;
        (void)yoff;
        (void)wet;
    }
    /* true: the renderer clips the world's picture to the window (view_mask), so the tiles around it (VIEW_MARGIN)
       are drawn and only the window shows; false: the picture shows what is drawn */
    virtual bool clips_view(void)
    {
        return false;
    }
    /* blacks out the world outside the window: the diamond of the tiles VIEW_MARGIN..TILEX-VIEW_MARGIN, inside the
       rectangle rx, ry, rw, rh (the world's area; xoff/yoff as fog's). Last of the world's items. Only the GPU
       renderer draws it. */
    virtual void view_mask(int xoff, int yoff, int rx, int ry, int rw, int rh)
    {
        (void)xoff;
        (void)yoff;
        (void)rx;
        (void)ry;
        (void)rw;
        (void)rh;
    }

    virtual int width(void) = 0; /* the canvas */
    virtual int height(void) = 0;
    virtual float cycle_gamma(void) = 0; /* F10: the next step of brightness, 1 = as drawn */
    virtual void log_stats(void) = 0;    /* F11: the renderer's numbers, to the chat */
    virtual void init_failure_text(int code, char *buf, int len) = 0; /* why init() returned code */
    /* true: the renderer is paced by the display (vsync) and the game draws extra frames between ticks, with the
       characters and the camera moved part of the way (interp.h) */
    virtual bool smooth(void)
    {
        return false;
    }

    /* puttext with printf formatting */
    void xputtext(int x, int y, int font, const char *format, ...) __attribute__((format(printf, 5, 6)))
    {
        va_list args;
        char buf[1024];

        va_start(args, format);
        vsnprintf(buf, sizeof buf, format, args);
        va_end(args);
        puttext(x, y, font, buf);
    }
};

#endif
