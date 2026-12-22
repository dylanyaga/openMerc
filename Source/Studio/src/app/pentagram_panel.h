/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The Pentagrams workflow's panels: the list of pentagrams (or of their templates) on the left; on the right a
   pentagram's number and level (what they mean for the quest), or the level of several at once. */
#ifndef STUDIO_PENTAGRAM_PANEL_H
#define STUDIO_PENTAGRAM_PANEL_H

#include <set>
#include "app/item_panel.h"

struct PentagramUi {
    int shown_level = -1; /* the list shows only pentagrams of this level, -1 = any */
    int bulk_level = 21;  /* the level to give several at once */
};

/* the left panel: the level of a new pentagram, then the templates or the pentagrams on the map */
void pentagram_list(Editor &ed, const MapData &map, ItemUi &ui, PentagramUi &state);
/* the right panel: the selected pentagram, or `picked` (a selection of items) when it holds several */
ItemPanelResult pentagram_form(Editor &ed, MapData &map, SpriteStore &store, ItemUi &ui, PentagramUi &state,
                               const std::set<int> &picked);
/* the number and level of the pentagrams that stand on the map, to label them */
struct PentagramLabel {
    int x, y, number, level;
    bool duplicate; /* another pentagram has the same number */
};
std::vector<PentagramLabel> pentagram_labels(const MapData &map);

#endif
