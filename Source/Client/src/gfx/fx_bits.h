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
 * The effect word on every corner of a quad (QuadBatch::fx): what the shader
 * that draws it (QuadBatch::program) does besides showing its picture. Read by
 * C++ and by the shaders (shaders/common.glsl includes it), so there are only
 * #defines here: a change is followed by shaders/build.sh.
 */
#ifndef OPENMERC_FX_BITS_H
#define OPENMERC_FX_BITS_H

/* ---- sprites (sprite.frag): bits 0..3 the light level (0 bright .. 15 dark), then what the game asks for ---- */

#define FX_LIT        (1u << 4) /* marked by the mouse */
#define FX_SELECTED   (1u << 5) /* the selected character */
#define FX_HIDDEN     (1u << 6) /* an unseen one: dark */
#define FX_STONED     (1u << 7) /* grey */
#define FX_INFRARED   (1u << 8) /* infravision */
#define FX_UNDERWATER (1u << 9)
#define FX_SNOWY      (1u << 10) /* snow on its top, as deep as FX_SNOW_DEPTH says, 0..255 */

/* what the renderer adds: a floor tile; a reflection in the puddles */
#define FX_FLOOR      (1u << 11)
#define FX_REFLECTION (1u << 12)

#define FX_MIRRORED (1u << 31) /* seen in a mirror: only what lies in the picture, its colours a little colder */

/* a plant in the wind (game/sway.h): how it moves, 0 = not, and its tile's place in the wave, 0..63 */
#define FX_SWAY_AT       13
#define FX_SWAY_MASK     3u
#define FX_WAVE_AT       24
#define FX_WAVE_MASK     63u
#define FX_SNOW_DEPTH_AT 16

/* it has the light of the light map (gfx/shaders/light_map.glsl), not a level of its own */
#define FX_LIGHTED (1u << 30)
/* it fills its tile (a wall) or hangs on what does: its sides have the light that falls on them. How high it is, in
   pixels, is where others have their place in the wave */
#define FX_BLOCK           (1u << 15)
#define FX_BLOCK_HEIGHT_AT 24
#define FX_BLOCK_HEIGHT    63u

/* a character with a spell on it: which of the lights that move is its own (1..63, 0 = none). It shines on all round
   the character, not on the character, who keeps its colours inside the spell's glow */
#define FX_OWN_LIGHT_AT 24
#define FX_OWN_LIGHT    63u

/* ---- weathers (weather.frag, falling.vert): the word is the kind ---- */

#define WEATHER_FOG         0u
#define WEATHER_CLOUDS      1u
#define WEATHER_PUDDLES     2u
#define WEATHER_RAIN        3u
#define WEATHER_RAIN_RINGS  4u
#define WEATHER_SNOW        5u
#define WEATHER_SNOW_GROUND 6u
#define WEATHER_EMBERS      7u
#define WEATHER_GLINTS      8u
#define WEATHER_KIND_MASK   15u
#define WEATHER_LIGHTED     16u /* the world has a light map (Renderer::light): what lies on the ground reads it */

/* What falls or rises (falling.vert) is laid out on the world's pixels in cells, one or none in each (and layer): their
   size, and how far above the point on the ground it belongs to one of them can be seen */
#define RAIN_CELL_W  26
#define RAIN_CELL_H  22
#define RAIN_REACH   84
#define RAIN_LAYERS  1
#define SNOW_CELL_W  30
#define SNOW_CELL_H  26
#define SNOW_REACH   94
#define SNOW_LAYERS  2
#define EMBER_CELL_W 26
#define EMBER_CELL_H 20
#define EMBER_REACH  128
#define EMBER_LAYERS 2
#define GLINT_CELL_W 15
#define GLINT_CELL_H 11
#define GLINT_REACH  6
#define GLINT_LAYERS 2

/* ---- the light map (gfx/shaders/light.glsl): the sources it can have, the first is the sun; the tiles it covers each
   way (TILEX, TILEY), its pixels for one; how many tiles long a shadow can be ---- */
#define LIGHTS_MOST  96
#define LIGHT_TILES  56
#define LIGHT_PIXELS 8
#define SHADOW_REACH 5.0
/* a tile's length in pixels, upright and across what is seen; the light that is full light; the heights of what fills the
   tiles are kept in so many tiles for 255 */
#define TILE_HIGH   19.6
#define TILE_WIDE   22.6
#define LIGHT_UNIT  64.0
#define HEIGHT_UNIT 8.0
#define TILE_ROOF   1
#define TILE_WINDOW 2  /* light gets through the hole in it */
#define TILE_HOLE   16 /* and its sides show that hole: the light on them is worked out (an arch has it painted) */
#define TILE_HIDDEN 32 /* a room nobody sees into: it stops light as a wall does, and no light falls on it */
/* a shut door: it stands in the middle of its tile, along x or along y of the map */
#define TILE_DOOR_X 4
#define TILE_DOOR_Y 8
/* the sides of its tile a fence goes to from the middle (shadow.frag): north is -x, west is -y */
#define FENCE_NORTH 1
#define FENCE_SOUTH 2
#define FENCE_WEST  4
#define FENCE_EAST  8
/* and so far: a corner to its tile's sides, a straight one as far as its picture (a sign is wider than its posts) */
#define FENCE_CORNER   0.5
#define FENCE_STRAIGHT 0.8
/* how fast light gets less with the height of what it comes from: a high lamp has a wide pool, a low fire a small one */
#define LIGHT_SPREAD 0.35
/* of the day's light: what comes from the sky, not from the sun */
#define SKY_PART 0.14
/* what is left of a lamp's light by day where the sun shines, or it would light the shadows of things there */
#define LAMP_BY_DAY 0.15
/* how many tiles a light of that strength reaches: what is further away gets nothing to speak of */
#define LIGHT_REACH(strength) min(10.5, sqrt((strength) / 0.6))

/* the noise of the weathers' sheets (gfx/noise.h): it repeats after so many units, each so many pixels */
#define NOISE_UNITS 64
#define NOISE_STEPS 16

/* ---- the spells' pictures (spells.frag): bits 0..1 the shape, the fire's progress (0..63) above ---- */

#define SPELL_PLAIN          0u /* the quad in its colour */
#define SPELL_GLOW           1u /* a soft round light */
#define SPELL_SHAPE          2u /* a sprite's shape in one colour */
#define SPELL_FIREBALL       3u
#define SPELL_KIND_MASK      3u
#define SPELL_PROGRESS_AT    2
#define SPELL_PROGRESS_STEPS 63u

#endif
