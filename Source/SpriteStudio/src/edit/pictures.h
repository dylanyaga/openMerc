/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The pictures of the character being worked on, each drawn when it is first asked for: a slider that is dragged draws
   only what is on the screen. */
#ifndef FIGURES_PICTURES_H
#define FIGURES_PICTURES_H

#include <map>
#include <vector>

#include "draw/character_set.h"
#include "edit/document.h"

class Pictures {
  public:
    /* from now on those of `document` as it is; what was drawn of an older one is forgotten */
    void follow(const Document &document);
    /* draws those that are not there yet, on several cores */
    void want(const std::vector<int> &offsets);
    const Picture &at(int offset);

  private:
    Figure figure;
    PoseSet poses;
    unsigned revision = 0;
    bool any = false;
    std::map<int, SetPicture> all;
    PictureSet drawn;
};

#endif
