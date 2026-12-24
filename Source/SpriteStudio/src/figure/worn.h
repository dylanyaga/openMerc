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
#ifndef FIGURES_WORN_H
#define FIGURES_WORN_H

#include "figure/figure.h"

/* what he has at a place, or nullptr */
const Worn *worn_at(const Figure &figure, Place place);

/* He gets what the look has at this place, instead of what he had there; nothing if the look has nothing. An arm or a leg
   also fits his other side. A material he has already under that name keeps his colours. */
void put_on(Figure &figure, const Figure &look, Place place);

/* what is taken of a look: its sliders; all it wears, and its colours; which limbs are rotten or bones */
struct Taken {
    bool shape = true, clothes = true, limbs = true;
};
void take_look(Figure &figure, const Figure &look, const Taken &taken);

/* he without his body: for others to put on */
Figure look_of(const Figure &figure);

/* As he is drawn: his sliders applied, the covered parts in their clothes' material, the hidden ones gone, and
   where flesh or cloth is torn. Tight clothes keep the shape of the flesh over bare bones. Nothing is worn any more; all
   of it is his body. */
Figure as_seen(const Figure &figure);

/* for each material what is made of it, by name ("body" is he himself); nothing if it is not seen */
std::vector<std::vector<std::string>> seen_on(const Figure &figure);

#endif
