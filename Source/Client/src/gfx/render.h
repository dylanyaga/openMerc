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
 * What the game draws through: the Renderer interface (app().renderer). There
 * is one, GpuRenderer (gfx/gpu_renderer.h); the tests have doubles. Positions
 * are canvas pixels; nr is a sprite number, effect the light level and the
 * marks it is drawn with (gfx/fx_bits.h). It draws what it is told and asks
 * nothing of the game's state.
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
constexpr color_t COL_BLACK = 0, COL_RED = rgb(255, 0, 0), COL_GREEN = rgb(0, 255, 0), COL_BLUE = rgb(0, 0, 255),
                  COL_YELLOW = rgb(255, 255, 0);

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

/* ---- the world ---- */

/* the middle of the lower edge of what stands on a tile, on the canvas as it is without a zoom (game/iso.h) */
struct Foot {
    int x, y;
};
/* how the world is looked at */
struct WorldView {
    float zoom = 1.0f; /* it is drawn so much larger ... */
    int zoom_x = 0;    /* ... about this point of the canvas */
    int zoom_y = 0;
    int map_x = 0; /* the map position of the window's tile 0, 0: the weathers' patterns lie on the map */
    int map_y = 0;
};
/* a picture standing in the world */
struct WorldSprite {
    int nr = 0;
    unsigned int effect = 0; /* its light level and marks (gfx/fx_bits.h) */
    int alpha = 0;           /* how opaque it is, 1..255; 0 = fully */
    color_t tint = 0;        /* its colours are multiplied by this one; 0 = they are not */
    int shift_x = 0;         /* the picture is this many pixels to the right of its foot and this many below it: */
    int shift_y = 0;         /* it still stands where the foot is (a cup on a table, a shield on a wall) */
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
    unsigned int version = 0;       /* another one when a value has changed, 0 = not known */
};

/* the map seen so far, for the minimap */
struct Minimap {
    const color_t *colours; /* of the 1024 x 1024 tiles, indexed y + x * 1024 */
    unsigned int version;   /* another one when a colour has changed (the picture is kept until then), 0 = not known */
    int x, y;               /* the tile in the middle */
    int zoom;               /* a tile is 2 * zoom pixels wide and zoom high */
};

class Renderer {
  public:
    virtual ~Renderer() = default;

    /* ---- the screen ---- */
    virtual int init(int x, int y) = 0;                               /* starts it with a canvas so big: 0 = fine */
    virtual void init_failure_text(int code, char *buf, int len) = 0; /* why init() returned code */
    virtual void deinit(void) = 0;
    /* a canvas of another size; integer_scale: shown at the largest whole-number scale that fits */
    virtual int resize(int w, int h, int integer_scale) = 0;
    virtual int width(void) = 0; /* the canvas */
    virtual int height(void) = 0;
    virtual int isvisible(void) = 0; /* 0 while the window is minimized: nothing needs to be drawn */
    virtual void flip(void) = 0;     /* shows what was drawn since the last time */
    /* paced by the display (vsync): the game draws extra frames between its ticks, with the characters and the camera
       moved part of the way (game/interp.h) */
    virtual bool smooth(void) = 0;
    virtual void savescreen(void) = 0;   /* F9: the picture into a file */
    virtual float cycle_gamma(void) = 0; /* F10: the next step of brightness, 1 = as drawn */

    /* ---- the interface ---- */
    virtual void fillrect(int xf, int yf, int xs, int ys, color_t col) = 0;
    virtual void dimrect(int xf, int yf, int xs, int ys, color_t bg) = 0;  /* halfway to the colour */
    virtual void showbox(int xf, int yf, int xs, int ys, color_t col) = 0; /* its outline */
    virtual void showbar(int xf, int yf, int xs, int ys, color_t col) = 0; /* see-through */
    /* the box dx,dy,w,h filled with the repeating gold line piece */
    virtual void border_rect(Border border, int dx, int dy, int w, int h) = 0;
    /* the box dx,dy,w,h filled with the repeating stone */
    virtual void stone_rect(Stone stone, int dx, int dy, int w, int h) = 0;
    /* the whole canvas filled with the repeating sprite */
    virtual void tile_sprite(int nr) = 0;
    /* a sprite with its upper left corner there, every pixel scale x scale */
    virtual void icon(int nr, int x, int y, unsigned int effect = 0, int scale = 1) = 0;
    /* the minimap as the world is seen, in the w x h box at x, y */
    virtual void minimap(const Minimap &map, int x, int y, int w, int h) = 0;
    virtual color_t get_avgcol(int nr) = 0; /* the sprite's average colour, 0 = none */

    /* ---- text ---- */
    virtual void put_char(int xpos, int ypos, char font, int c) = 0;
    virtual void puttext(int x, int y, int font, const char *text) = 0;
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
    /* a glyph (and a line of them) in a style; font as for put_char */
    virtual void styled_char(int x, int y, int font, int c, const TextStyle &style) = 0;
    void styled_text(int x, int y, int font, const TextStyle &style, const char *text)
    {
        for (; *text; text++) {
            styled_char(x, y, font, *text, style);
            x += 6 * (style.scale < 1 ? 1 : style.scale);
        }
    }

    /* ---- the world ---- */

    /* what is drawn until end_world() is the world, zoomed as the view says; the rest is not */
    virtual void begin_world(const WorldView &view) = 0;
    virtual void end_world(void) = 0;
    /* a sprite standing there */
    virtual void sprite(const WorldSprite &what, Foot foot) = 0;
    /* a floor: the light level (0..15) at the corners of its diamond (left, top, bottom, right as the tile grid lies:
       grid corners (x,y), (x,y+1), (x+1,y), (x+1,y+1)) runs from one to the next across the tile */
    virtual void floor(int nr, unsigned int effect, const unsigned char corner[4], Foot foot) = 0;
    /* a name, in the middle over the tile; it keeps its size when the world is zoomed. After all the world's sprites and
       weathers, before the mask */
    virtual void name(const char *text, Foot foot) = 0;
    /* a quest's mark ("!" or "?") in its colour, on the line over the name; it has the name's size and keeps it too. After
       all the world's sprites and weathers, before the mask */
    virtual void mark(char what, color_t colour, Foot foot) = 0;
    virtual void shadow(int nr, Foot foot) = 0;
    /* the picture a spell draws round a character (Common/spell_visuals.h): its kind, its age in sixteenths of a tick,
       behind (front false) or in front of the character, whose sprite is body (0 = nobody) */
    virtual void spell(int kind, int age16, bool front, Foot foot, int body) = 0;
    /* the reflection of a character's sprite in the puddles below it: drawn upside down under the feet and only where
       the ground is a puddle; wet (1..255) is the wetness at its tile */
    virtual void reflection(const WorldSprite &what, Foot foot, int wet) = 0;
    /* the wind over the world (the server's: a direction in degrees, 0 = toward +x of the map, and a strength 0..100):
       the clouds drift with it, rain and snow lean with it */
    virtual void wind(int direction, int strength) = 0;
    /* a weather over what is drawn so far (the ones that lie on the ground before the objects, the others last): how
       much of it there is over each tile of the window, as a grid; first = the foot of the window's tile 0, 0. What a
       sprite() put up has the weather of the tile it stands on, and hides what is behind it; no more of the world's
       sprites after the first of the others */
    virtual void weather(Weather what, const WeatherGrid &grid, Foot first) = 0;
    /* the stone over the world outside the window: outside the diamond of the tiles VIEW_MARGIN..TILEX-VIEW_MARGIN,
       inside the rectangle x, y, w, h (the world's area). Last of the world's items. */
    virtual void view_mask(Foot first, int x, int y, int w, int h) = 0;
};

#endif
