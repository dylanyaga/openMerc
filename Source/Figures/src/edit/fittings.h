/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Small pictures of the character trying things on: drawn again when he or what is tried has changed. */
#ifndef FIGURES_FITTINGS_H
#define FIGURES_FITTINGS_H

#include <functional>
#include <string>
#include <vector>

#include "draw/picture.h"
#include "edit/document.h"

class Fittings {
  public:
    /* `count` pictures of him standing: put(i, figure) changes him for each. `what` names what is tried. */
    void show(const std::string &what, const Document &document, int facing, size_t count,
              const std::function<void(size_t, Figure &)> &put);
    const Picture &at(size_t i) const
    {
        return drawn[i];
    }

  private:
    std::string shown;
    unsigned revision = 0;
    std::vector<Picture> drawn;
};

#endif
