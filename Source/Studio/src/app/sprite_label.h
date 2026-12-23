/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Shared widgets that show a sprite as a picture with a name instead of a bare number: the chip (picture and name),
   and the preview that draws a sprite with an alpha and a tint (a record form's own, not yet applied) over a checker
   board, so what the game will draw is seen while it is edited. */
#ifndef STUDIO_SPRITE_LABEL_H
#define STUDIO_SPRITE_LABEL_H

#include <string>
#include "gfx/sprite_store.h"
#include "world/map_data.h"
#include "world/sprite_names.h"

/* the colour a record's alpha (0 = solid, 1..255) and tint (0xRRGGBB, 0 = none) multiply a sprite by, as 0..1 floats */
inline void look_colour(int alpha, unsigned tint, float out[4])
{
    out[0] = out[1] = out[2] = 1;
    if (tint) {
        out[0] = (float)(tint >> 16 & 255) / 255.f;
        out[1] = (float)(tint >> 8 & 255) / 255.f;
        out[2] = (float)(tint & 255) / 255.f;
    }
    out[3] = alpha > 0 ? (float)(alpha < 255 ? alpha : 255) / 255.f : 1.f;
}

/* the sprite in a box x box square over a checker board, drawn with the alpha and tint; nullptr draws the board only */
void sprite_preview(const Sprite *s, float box, int alpha, unsigned tint);

/* the sprite number a record form shows: the first of an item's `sprite` array, or a character's `sprite` */
int form_sprite(const TomlTable &form);
/* the preview of a record form's sprite with the form's own alpha and tint, and its name below */
void form_preview(SpriteStore &store, const TomlTable &form, int sprite, int name_sprite = -1, float box = 64);

/* a row of a list: the picture, `row` high, and a text beside it; true when it was clicked */
bool picture_row(const Sprite *s, const std::string &text, bool chosen, float row);

/* a small picture with the sprite's name (or `fallback` when it has none) and its number, on one line */
void sprite_chip(SpriteStore &store, int sprite, const char *fallback, float box = 40);

#endif
