/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a figure wears: put on, taken off, and what is seen of it. */
/* Choosing a colour and how it shines. */
#ifndef FIGURES_COLOUR_EDITOR_H
#define FIGURES_COLOUR_EDITOR_H

#include "imgui.h"
#include "figure/figure.h"

inline ImVec4 shown(const Colour &c)
{
    return {(float)c.r / 255, (float)c.g / 255, (float)c.b / 255, 1};
}

/* ready colours, any colour, and what the surface is like */
void colour_editor(Material &m);

#endif
