/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What he wears and is made of, place by place, and what there is for each: pieces, limbs, emblems and whole looks. */
#ifndef FIGURES_WEARING_PANEL_H
#define FIGURES_WEARING_PANEL_H

#include <span>

#include "app/draw_emblem.h"
#include "app/textures.h"
#include "edit/document.h"
#include "edit/fittings.h"
#include "edit/wardrobe.h"

struct PlaceRow;

class WearingPanel {
  public:
    /* `there_is`: what he can put on; `grid`: where an emblem is drawn */
    WearingPanel(const Wardrobe &there_is, DrawEmblem &grid) : wardrobe(there_is), draw_emblem(grid)
    {}

    void clothes(Document &document, Textures &textures);
    void limbs(Document &document, Textures &textures);
    /* true when an emblem is to be drawn: the grid has begun with it */
    bool emblems(Document &document, Textures &textures);
    /* true when his look is to become a preset */
    bool presets(Document &document, Textures &textures);
    /* there are other things to put on now */
    void wardrobe_changed()
    {
        fittings = {};
    }

  private:
    bool things(std::span<const PlaceRow> rows, Place &chosen, Document &document, Textures &textures);
    bool emblem_buttons(const PlaceRow &row, const Document &document);
    void pieces(const PlaceRow &row, Document &document, Textures &textures);

    const Wardrobe &wardrobe;
    DrawEmblem &draw_emblem;
    Fittings fittings;
    /* whose things are shown */
    Place chosen_clothes = Place::Weapon, chosen_limb = Place::Head, chosen_emblem = Place::OnChest;
    Taken preset_parts; /* what is taken from a preset */
};

#endif
