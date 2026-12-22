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
 * The effect word that goes with every sprite (Renderer::copysprite) and every
 * corner of a quad: bits 0..3 the light level (0 bright .. 15 dark), then these
 * flags. sprite.frag reads the same bits; it is not generated from this file:
 * a change here is a change there.
 */
#ifndef OPENMERC_FX_BITS_H
#define OPENMERC_FX_BITS_H

/* what the game asks for */
inline constexpr unsigned FX_LIT = 1u << 4;      /* marked by the mouse */
inline constexpr unsigned FX_SELECTED = 1u << 5; /* the selected character */
inline constexpr unsigned FX_HIDDEN = 1u << 6;   /* an unseen one: dark */
inline constexpr unsigned FX_STONED = 1u << 7;   /* grey */
inline constexpr unsigned FX_INFRARED = 1u << 8; /* infravision */
inline constexpr unsigned FX_UNDERWATER = 1u << 9;
inline constexpr unsigned FX_SNOWY = 1u << 10; /* snow on its top, as deep as bits 20..27 say */

/* what the renderer adds: the light at the corners of a floor tile (bits 12, 20, 24, 28: four bits each) ... */
inline constexpr unsigned FX_CORNER_LIGHT = 1u << 18;
/* ... a reflection in the puddles ... */
inline constexpr unsigned FX_REFLECTION = (1u << 19) | (1u << 23);
/* ... a weather over the whole view, read from its grid ... */
inline constexpr unsigned FX_FOG = 1u << 17;
inline constexpr unsigned FX_CLOUDS = 1u << 19;
inline constexpr unsigned FX_PUDDLES = (1u << 19) | (1u << 20);
inline constexpr unsigned FX_RAIN = (1u << 19) | (1u << 21);
inline constexpr unsigned FX_RAIN_RINGS = (1u << 19) | (1u << 22);
inline constexpr unsigned FX_SNOW = (1u << 19) | (1u << 24);
inline constexpr unsigned FX_SNOW_GROUND = (1u << 19) | (1u << 25);
inline constexpr unsigned FX_EMBERS = (1u << 19) | (1u << 26);
inline constexpr unsigned FX_GLINTS = (1u << 19) | (1u << 27);
/* ... and the spells' shapes: a tent of light, a soft round glow, a sprite's shape in one colour, a ball of fire (its
   progress in bits 20..25) */
inline constexpr unsigned FX_TENT = 1u << 16;
inline constexpr unsigned FX_GLOW = (1u << 16) | (1u << 26) | (1u << 28);
inline constexpr unsigned FX_SHAPE = (1u << 16) | (1u << 26) | (1u << 29);
inline constexpr unsigned FX_FIREBALL = (1u << 16) | (1u << 26) | (1u << 30);

#endif
