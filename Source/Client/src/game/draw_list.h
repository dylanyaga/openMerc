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
 * to the Renderer. Gathering touches no Renderer, so a GPU renderer batches
 * the same list the software one walks. The minimap's colours the world
 * pass used to write while drawing are recorded as MapColour and applied by
 * apply_map_colours(), in the order the old loop wrote them.
 */
#ifndef OPENMERC_DRAW_LIST_H
#define OPENMERC_DRAW_LIST_H

#include <string>
#include <vector>

class Renderer;

struct DrawItem {
    enum Kind : unsigned char {
        Sprite,     /* copysprite(nr, effect, x, y, xoff, yoff) */
        Shadow,     /* shadow(nr, x, y, xoff, yoff) */
        Alpha,      /* alphaeffect_magic(nr = kinds, effect = strength, x, y, xoff, yoff) */
        SpellFx,    /* spell_visual(nr = kind, effect = age in 1/16 ticks, x, y, xoff, yoff, front = wet != 0, body) */
        Name,       /* gputtext(x, y, font 1, names[nr], xoff, yoff) */
        Clouds,     /* clouds(the world's cloud cover, xoff, yoff): their shadows on the ground, under the fog */
        Fog,        /* fog(the world's fog, xoff, yoff): over everything the world drew */
        Rain,       /* rain(the world's rain, xoff, yoff): last, the drops falling over everything */
        Splash,     /* the rings where the rain lands (xoff, yoff): after the floors, before the objects */
        Puddles,    /* puddles(the world's wetness, xoff, yoff): on the ground, before the rings and the objects */
        Snow,       /* snow(the world's snow, xoff, yoff): last, the flakes falling over everything */
        Dust,       /* glints(the world's dust, xoff, yoff): last, the ice crystals glinting in the air */
        Ash,        /* embers(the world's ash, xoff, yoff): last, the embers rising over everything */
        SnowGround, /* snow_ground(the world's snow cover, xoff, yoff): on the ground, before the objects */
        Mask, /* view_mask(xoff, yoff, the world's area): the margin tiles' picture cut away; not moved between ticks */
        Reflect /* reflect(nr, effect, x, y, xoff, yoff, wet = wet): a character's reflection in the puddles, drawn
                   with the character (the objects in front of it are drawn later) */
    };
    Kind kind = Sprite;
    int nr = 0;
    int effect = 0;
    int x = 0, y = 0; /* the tile's canvas position (tile * 32) */
    int xoff = 0, yoff = 0;
    bool lit = false; /* the floor's light is blended across the tile: corner[] is the light at its corners */
    unsigned char corner[4] = {}; /* left, top, bottom, right (render.h copysprite_lit) */
    int wet = 0;                  /* Reflect: the wetness of the tile, 1..255 */
    unsigned char alpha = 0;      /* Sprite: how opaque (1..255, 0 = fully) */
    unsigned int tint = 0;        /* Sprite: 0xRRGGBB the sprite is multiplied by, 0 = none (GPU renderer only) */
    int body = 0;                 /* SpellFx: the sprite of the character the picture is round, 0 = nobody */
    int ch = 0; /* the character this belongs to (it moves with it between ticks), 0 = the tile's own */
};

struct MapColour { /* xmap[index] = the average colour of sprite */
    int index = 0;
    int sprite = 0;
    bool only_if_unset = false; /* floor: only where nothing (or the player's marker) is yet */
};

struct DrawList {
    std::vector<DrawItem> items;
    std::vector<MapColour> colours;
    std::vector<std::string> names;
    bool selected_visible = false; /* the selected character is on a visible tile */

    void clear(void);
};

/* init = 0: the empty world (no map yet); otherwise the map from client().world and client().screen's offset */
/* with_margin false (the software renderer cannot clip the picture to the window): the tiles around the window are left out */
void gather_world(DrawList &list, int init, bool with_margin = true);
void submit_draw_list(const DrawList &list, Renderer &renderer);
void apply_map_colours(const DrawList &list, Renderer &renderer);

#endif
