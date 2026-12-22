/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The left panel's lists of placed items: the filter's rule and the table every workflow shows its items in. A click on
   a row selects the item and asks the camera to go to it. */
#ifndef STUDIO_ITEM_LIST_H
#define STUDIO_ITEM_LIST_H

#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>
#include "app/item_panel.h"
#include "app/list_table.h"

/* whether the filter `want` (in lower case) lets the item through: empty, the item's place "x,y", one of `equal`, or a
   part of one of `within` */
bool filter_passes(const std::string &want, const PlacedItem &it, std::initializer_list<std::string> within,
                   std::initializer_list<std::string> equal = {});

/* "(x,y)", as the lists write a place */
std::string place_text(const PlacedItem &it);

struct ItemRow {
    int item;                       /* index into map.items */
    std::vector<std::string> cells; /* one for each column */
    std::string tip;                /* shown when the mouse rests on the row */
    std::optional<ImVec4> colour;   /* of a row that something is wrong with */
};

/* the table; `row` is asked only for the rows in sight. `scroll`: see begin_list */
void item_rows(const char *id, std::initializer_list<ListColumn> columns, bool scroll, const MapData &map, ItemUi &ui,
               size_t count, const std::function<ItemRow(size_t)> &row);

/* "Templates / On the map": true when the items on the map are to be listed, else the templates were (a click on one
   arms it and takes the Place tool) */
bool placed_or_templates(Editor &ed, const MapData &map, ItemUi &ui);

#endif
