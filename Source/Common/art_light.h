/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a picture is to the light of the client: a line of a sprite's file (Common/sprite_book.h). */
#pragma once

/* what a picture is to the light. It goes by the picture, not by the tile it is on: a wall one can walk through is lit
   like the real ones beside it. */
enum class ArtForm {
    Thing,    /* stands on its tile and throws its outline as a shadow */
    Wall,     /* fills its tile, as high as its picture */
    Window,   /* a wall with a hole the light gets through */
    Arch,     /* the same, but the shades of its hole are in the picture: its sides are lit as a wall's */
    DoorX,    /* a shut door in the middle of its tile, along x of the map (north to south); of an asset of several
                 pictures only the first, the next is the open door */
    DoorY,    /* the same along y (west to east) */
    NoShadow, /* lies flat, or the light goes through it */
    FenceX,   /* a flat thing with gaps (slats, bars) through the middle of its tile, along x */
    FenceY,   /* along y */
    FenceNW,  /* a corner: from the middle of the tile to two of its sides, north (-x) and west (-y) */
    FenceNE,
    FenceSW,
    FenceSE
};
constexpr int ART_FORMS = 13;

/* what the light needs to know of a picture; nothing of it is worked out from the picture's look */
struct ArtLight {
    ArtForm form = ArtForm::Thing;
    int flame = -1; /* what shines: the row of the picture its light comes from, counted from the top */
    /* where it touches the ground, in pixels to the right of and below the middle of its tile: its shadow starts there.
       A picture stands with that middle 8 pixels over its lower edge */
    int stand_x = 0, stand_y = 0;

    bool operator==(const ArtLight &) const = default;
};
