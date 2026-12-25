/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The part of a picture that a small one shows: his head, his trunk, or all of him. */
#ifndef FIGURES_CUT_OUT_H
#define FIGURES_CUT_OUT_H

#include <utility>

#include "imgui.h"
#include "draw/picture.h"

/* what a small picture shows of him */
enum class Cut {
    All,
    Head,
    Trunk,
    Middle /* all of his height, only as wide as he is standing */
};

/* the corners of that part of his picture, as shares of it */
std::pair<ImVec2, ImVec2> cut_out(const Picture &picture, Cut cut);

#endif
