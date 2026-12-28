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
 * What the world view shows this frame, as data: gather_world() reads the
 * game's state (the map, the settings, the highlight, the player's pending
 * action) and fills a DrawList in drawing order; submit_draw_list() hands it
 * to the Renderer. Gathering touches no Renderer.
 */
#ifndef OPENMERC_DRAW_LIST_H
#define OPENMERC_DRAW_LIST_H

#include <string>
#include <vector>

#include "gfx/render.h" /* Weather */

struct DrawItem {
    enum Kind : unsigned char {
        Sprite,
        Floor, /* a sprite that lies */
        Spell,
        Name,
        QuestMark, /* over the head of who has a quest for the player */
        Weather,
        Mirror,    /* who is seen in one (look_into_mirrors); nr 0 = nobody */
        Mask,      /* the margin tiles' picture cut away; not moved between ticks */
        Reflection /* a character's, in the puddles; drawn with him (the objects in front of him are drawn later) */
    };
    Kind kind = Sprite;
    int x = 0, y = 0;       /* the tile of the window */
    int xoff = 0, yoff = 0; /* pixels to add to its place on the canvas */
    int ch = 0;             /* the character this belongs to (it moves with it between ticks), 0 = the tile's own */

    int nr = 0;                           /* the sprite; Spell: of the character the picture is round, 0 = nobody */
    int effect = 0;                       /* its light level and marks (gfx/fx_bits.h) */
    bool on_wall = false;                 /* Sprite: it hangs on the wall that fills the tile */
    int casts = 0;                        /* Sprite: it stands there and throws this one's shadows, 0 = none */
    bool item = false;                    /* Sprite: an item that can be pointed at, */
    int map_x = 0, map_y = 0;             /* and where it is on the map */
    unsigned char alpha = 0;              /* Sprite: how opaque (1..255, 0 = fully) */
    unsigned int tint = 0;                /* Sprite: 0xRRGGBB the sprite is multiplied by, 0 = none */
    int shift_x = 0, shift_y = 0;         /* Sprite: the picture's own shift from where it stands (WorldSprite) */
    const SpriteMirror *mirror = nullptr; /* Mirror: which, */
    int frame = 0;                        /* and its own sprite */
    int image_x = 0, image_y = 0;         /* Mirror: how far from the mirror's own foot that of the image is */
    int own_x = 0, own_y = 0;             /* and that of who is seen in it */
    int wet = 0;                          /* Reflection: the wetness of the tile, 1..255 */
    int spell = 0, age16 = 0;             /* Spell: its kind and its age in sixteenths of a tick */
    bool front = false;                   /* Spell: the part in front of the character */
    int name = 0;                         /* Name: which of the list's names */
    int mark = 0;                         /* QuestMark: which (merc_QuestMark) */
    ::Weather weather = {};               /* Weather: which */
};

/* one that a light makes of a sprite */
struct CastShadow {
    Caster thing;
    int x, y, xoff, yoff; /* as in DrawItem */
    int source;           /* of the world's light (Renderer::shadow) */
};

/* the same on a side of a wall, the one that looks to +x of the map or the one to -y */
struct WallShadow {
    CastShadow shadow;
    int wall_x, wall_y;
    bool to_x;
};

struct DrawList {
    std::vector<DrawItem> items;
    std::vector<CastShadow> shadows;
    std::vector<WallShadow> on_walls; /* by wall_y, then by wall_x */
    int xoff = 0, yoff = 0;           /* what the tiles are drawn with in this frame */
    std::vector<std::string> names;
    bool selected_visible = false; /* the selected character is on a visible tile */

    void clear(void);
};

/* init = 0: the empty world (no map yet); otherwise the map from client().world and client().screen's offset */
void gather_world(DrawList &list, int init);
void submit_draw_list(const DrawList &list, Renderer &renderer);

/* the thing (no person) whose picture is at that point of the unzoomed canvas, the one in front of the others; an item
   also when the point is at most two pixels beside it: a candle's stick is thin. nullptr = none */
const DrawItem *thing_drawn_at(const DrawList &list, Renderer &renderer, int x, int y);
/* what the tiles in the window show goes onto the minimap: the colour of the thing there, else of the floor where
   nothing was known yet; the player's own tile is marked. Once per tick */
void colour_minimap(Renderer &renderer);

#endif
