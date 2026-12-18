/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Pickers shared by the workspaces' forms: a template (character or item) chosen by name from a combo with a filter. */
#ifndef STUDIO_TEMPLATE_PICKER_H
#define STUDIO_TEMPLATE_PICKER_H

#include <string>
#include <vector>
#include "world/map_data.h"

struct PickEntry {
    int number;
    const std::string *name;
};

std::string lower_text(std::string s);
/* a combo that lists `all` by name, with a filter; `number` is what is chosen (the empty `none` = 0 cannot be chosen) */
bool pick_template(const char *id, const std::vector<PickEntry> &all, int &number, const char *none);
std::vector<PickEntry> char_entries(const MapData &map);
std::vector<PickEntry> item_entries(const MapData &map);

#endif
