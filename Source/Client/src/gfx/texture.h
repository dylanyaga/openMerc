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
 * A picture as what draws it sees it: where the GPU has it and how big it is.
 */
#ifndef OPENMERC_TEXTURE_H
#define OPENMERC_TEXTURE_H

#include "gfx/render.h" /* color_t */

struct SDL_GPUTexture;

struct Texture {
    SDL_GPUTexture *gpu = nullptr; /* pictures of one size, layer upon layer; nullptr: there is none */
    int layer = 0;                 /* which of them this is */
    int w = 0, h = 0;              /* pixels */
    color_t average = 0;           /* of the pixels that are there */
    SpriteShape shape;             /* where its pixels are */
};

/* no picture: a quad of it is its colour alone */
inline constexpr Texture PLAIN_COLOUR = {nullptr, -1, 1, 1, 0xFFFFFF};

#endif
