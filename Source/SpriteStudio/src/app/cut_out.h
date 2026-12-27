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

#include "imgui.h"
#include "draw/picture.h"

/* what a small picture shows of him */
enum class Cut {
    All,
    Head,
    Trunk,
    Middle /* all of his height, only as wide as he is standing */
};

/* the corners of a part of a picture, as shares of it */
struct CutOut {
    ImVec2 from, to;
};

/* the one between these pixels */
inline constexpr CutOut cut_between(int left, int top, int right, int bottom)
{
    constexpr auto SIZE = (float)PICTURE_SIZE;

    return {ImVec2((float)left / SIZE, (float)top / SIZE), ImVec2((float)right / SIZE, (float)bottom / SIZE)};
}

/* that part of his picture */
CutOut cut_out(const Picture &picture, Cut cut);

#endif
