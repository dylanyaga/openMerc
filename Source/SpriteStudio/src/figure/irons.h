/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What somebody in chains has on him. */
#ifndef FIGURES_IRONS_H
#define FIGURES_IRONS_H

#include "figure/figure.h"

/* him without his weapon and his hat: nobody in chains has them, and the iron goes around the head itself */
Figure disarmed(Figure figure);

/* Puts him in irons: a band around his head, one around each wrist and each ankle, over whatever he wears there. His
   hair, or his bald head, comes out above the one around his head. `seen` is as as_seen() leaves it. */
void put_in_irons(Figure &seen);

#endif
