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

/* what the renderer adds: a floor tile, the light at its corners in four bits each; a reflection in the puddles */
#define FX_FLOOR      (1u << 11)
#define FX_REFLECTION (1u << 12)

/* a plant in the wind (game/sway.h): how it moves, 0 = not, and its tile's place in the wave, 0..63 */
#define FX_SWAY_AT       13
#define FX_SWAY_MASK     3u
#define FX_WAVE_AT       24
#define FX_WAVE_MASK     63u
#define FX_SNOW_DEPTH_AT 16
/* sixteenths of a light level on top of bits 0..3, for what does not sway (it has no place in the wave) */
#define FX_LIGHT_PART_AT 24

/* the corners of a floor tile (no snow lies on one, and none sways) */
#define FX_CORNER_LEFT_AT   16
#define FX_CORNER_TOP_AT    20
#define FX_CORNER_BOTTOM_AT 24
#define FX_CORNER_RIGHT_AT  28

/* ---- weathers (weather.frag, falling.vert): the whole word is the kind ---- */

#define WEATHER_FOG         0u
#define WEATHER_CLOUDS      1u
#define WEATHER_PUDDLES     2u
#define WEATHER_RAIN        3u
#define WEATHER_RAIN_RINGS  4u
#define WEATHER_SNOW        5u
#define WEATHER_SNOW_GROUND 6u
#define WEATHER_EMBERS      7u
#define WEATHER_GLINTS      8u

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
