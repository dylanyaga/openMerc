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
 * The mirrors on the walls: who stands in front of one is seen in it. What is
 * in a mirror is what stands as far behind the wall as he does before it, seen
 * through the glass: his place, his steps and his facing are turned about the
 * wall, and his right hand is on the other side. In this view the last two are
 * the picture of another facing with its left and right exchanged.
 */
#ifndef OPENMERC_CLIENT_MIRROR_H
#define OPENMERC_CLIENT_MIRROR_H

#include "gfx/render.h"

struct DrawList;

/* a decoration that is a mirror. Who stands straight before its tile is seen in it, who stands beside that is not (the
   round ones hang over the next tile too). The two sides of a wall that are seen look towards -y and +x of the map */
struct WallMirror {
    Glass glass;
    bool to_x;    /* which of them it hangs on */
    int raise;    /* the image is so many pixels lower than its place says, so that the face is in the glass */
    int straight; /* and so many to the right: who is straight before the glass is in its middle */
};
/* the mirror with that sprite; nullptr: it is none */
const WallMirror *mirror_of(int sprite);

/* how a character's picture nr is seen in a mirror on that side of a wall, exchanged left and right */
int mirrored_picture(int status, int nr, bool to_x);

/* once a frame, when all are where they are drawn: the pictures in the mirrors (DrawItem::Mirror) */
void look_into_mirrors(DrawList &list, int xoff, int yoff);

#endif
