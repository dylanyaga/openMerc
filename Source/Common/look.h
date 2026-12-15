/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The look word of a character on a tile (the Tile message's ch_tint): the sprite's colour in bits 0..23 (0xRRGGBB, 0 =
   none) and flags above it. Shared by the server (view_sync) and the client. */
#ifndef OPENMERC_COMMON_LOOK_H
#define OPENMERC_COMMON_LOOK_H

#include <cstdint>

constexpr uint32_t LOOK_COLOUR_MASK = 0xFFFFFF;
constexpr uint32_t LOOK_NOSHADOW = 1u << 24; /* the character casts no shadow (CF_NOSHADOW) */

#endif
