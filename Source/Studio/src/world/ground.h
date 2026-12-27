/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Some floors are a family of look-alikes: painting the first picture of one puts down any of them, so a field is not a
   printed pattern. The sprite's file says which do (paint, Common/sprite_book.h). */
#pragma once

#include "Common/sprite_numbers.h"

/* the family a sprite is in; none: `sprite` is nullptr */
struct GroundFamily {
    const NamedSprite *sprite = nullptr;
    int base = 0;           /* its first picture, */
    bool is_base = false;   /* and whether that is the one asked for */
    bool at_random = false; /* false: the picture follows the tile */

    explicit operator bool() const
    {
        return sprite;
    }
};

inline GroundFamily ground_family_of(const NumberedSprites &sprites, int nr)
{
    const SpritePicture *const p = sprites.picture(nr);
    const NamedSprite *const of = p ? &sprites.book().sprites()[(size_t)p->sprite] : nullptr;

    if (!of || sprites.book().pictures()[(size_t)of->first].facts.paint == SpritePaint::One) {
        return {};
    }
    const SpritePicture &first = sprites.book().pictures()[(size_t)of->first];

    return {of, sprites.number_of(first.name), p == &first, first.facts.paint == SpritePaint::Random};
}

/* The sprite that painting `nr` at tile (x, y) puts down. `random(n)` gives a number 0..n-1 and is called once for a
   family that is picked at random and not at all for any other sprite. */
template <typename Random> int ground_variant(const NumberedSprites &sprites, int nr, int x, int y, Random random)
{
    const GroundFamily family = ground_family_of(sprites, nr);

    if (!family.is_base) {
        return nr;
    }
    const int side = pattern_side(family.sprite->count);

    return sprites.after(nr, family.at_random ? (int)random(family.sprite->count) : (x % side) * side + y % side);
}
