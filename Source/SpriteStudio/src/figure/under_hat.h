/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A hat sits on any head: what of the head is too tall or too wide for it stays inside. */
#ifndef FIGURES_UNDER_HAT_H
#define FIGURES_UNDER_HAT_H

#include <vector>

#include "figure/figure.h"

/* This part of a head as it is under the hat, whose parts on the head's bone these are; `length` is that bone's, in
   pixels. A face stays in the open: its front is covered from where the hat first closes in front of it, the sides and
   the back wherever there is hat. What has room, or stands outside the hat (a horn, a snout), is exactly as it was. */
Part under_hat(const Part &part, const std::vector<Part> &hat, double length);

#endif
