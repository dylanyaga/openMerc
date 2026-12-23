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
        Floor, /* a sprite that lies, with the light at its corners */
        Shadow,
        Spell,
        Name,
        QuestMark, /* over the head of who has a quest for the player */
        Weather,
        Mask,      /* the margin tiles' picture cut away; not moved between ticks */
        Reflection /* a character's, in the puddles; drawn with him (the objects in front of him are drawn later) */
    };
    Kind kind = Sprite;
    int x = 0, y = 0;       /* the tile of the window */
    int xoff = 0, yoff = 0; /* pixels to add to its place on the canvas */
    int ch = 0;             /* the character this belongs to (it moves with it between ticks), 0 = the tile's own */

    int nr = 0;                   /* the sprite; Spell: of the character the picture is round, 0 = nobody */
    int effect = 0;               /* its light level and marks (gfx/fx_bits.h) */
    bool walks = false;           /* its light is that of the floor under it (light_walkers) */
    unsigned char alpha = 0;      /* Sprite: how opaque (1..255, 0 = fully) */
    unsigned int tint = 0;        /* Sprite: 0xRRGGBB the sprite is multiplied by, 0 = none */
    int shift_x = 0, shift_y = 0; /* Sprite: the picture's own shift from where it stands (WorldSprite) */
    unsigned char corner[4] = {}; /* Floor: left, top, bottom, right (Renderer::floor) */
    int wet = 0;                  /* Reflection: the wetness of the tile, 1..255 */
    int spell = 0, age16 = 0;     /* Spell: its kind and its age in sixteenths of a tick */
    bool front = false;           /* Spell: the part in front of the character */
    int name = 0;                 /* Name: which of the list's names */
    int mark = 0;                 /* QuestMark: which (merc_QuestMark) */
    ::Weather weather = {};       /* Weather: which */
};

struct DrawList {
    std::vector<DrawItem> items;
    std::vector<std::string> names;
    bool selected_visible = false; /* the selected character is on a visible tile */

    void clear(void);
};

/* init = 0: the empty world (no map yet); otherwise the map from client().world and client().screen's offset */
void gather_world(DrawList &list, int init);
/* a character has the light of the floor where he is drawn, so it changes evenly as he walks and not from tile to tile.
   xoff, yoff: the offset the tiles are drawn with in this frame */
void light_walkers(DrawList &list, int xoff, int yoff);
void submit_draw_list(const DrawList &list, Renderer &renderer);
/* what the tiles in the window show goes onto the minimap: the colour of the thing there, else of the floor where
   nothing was known yet; the player's own tile is marked. Once per tick */
void colour_minimap(Renderer &renderer);

#endif
