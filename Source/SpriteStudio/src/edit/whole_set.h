/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* All pictures of the character, drawn while the window goes on: it takes about a second. */
#ifndef FIGURES_WHOLE_SET_H
#define FIGURES_WHOLE_SET_H

#include <future>
#include <string>

#include "draw/character_set.h"
#include "edit/document.h"
#include "edit/in_game.h"

class WholeSet {
  public:
    /* begins to draw `document` as it is now: what draw_cast() gives */
    void draw(const Document &document, CastAs as = CastAs::Character);
    /* the pictures, or nullptr while they are being drawn */
    const PictureSet *ready();
    /* losses() of them */
    const std::string &cut_off() const
    {
        return cut;
    }

  private:
    std::future<PictureSet> coming;
    PictureSet pictures;
    std::string cut;
};

/* where the character is cut off at the pictures' edge, a line for each motion: "Attack: 6 pictures, up to 14 pixels";
   empty if it is nowhere */
std::string losses(const PictureSet &pictures);

#endif
