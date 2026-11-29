/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#define ARRAYSIZE(a) (sizeof(a) / sizeof(a[0]))

// Sanity checks on map locations x and y
#define SANEX(x)     ((x) >= 0 && (x) < MAPX)
#define SANEY(y)     ((y) >= 0 && (y) < MAPY)
#define SANEXY(x, y) (SANEX(x) && SANEY(y))

// Convert (x,y) coordinates to absolute position
#define XY2M(x, y) ((x) + (y) * MAPX)

/* (The IS_*, HE_SHE..., CHPOSM wrappers are gone: use the entity handles,
   core/entity.h: Character(cn).is_player(), Item(in).sane(), ...) */
#include "core/entity.h"

/* *** SKILLS *** */

// Sanity check on skill number
#define SANESKILL(s) ((s) >= 0 && (s) < MAXSKILL)
