/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The colours of the character, each with what is made of it. */
#ifndef FIGURES_COLOURS_PANEL_H
#define FIGURES_COLOURS_PANEL_H

#include <string>
#include <vector>

#include "edit/document.h"

class ColoursPanel {
  public:
    void show(Document &document);

  private:
    std::vector<std::vector<std::string>> made_of; /* seen_on() the character at this revision */
    unsigned revision = 0;
};

#endif
