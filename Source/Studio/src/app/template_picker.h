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
    bool offered = true; /* in the list; one that isn't is still called by its name when it is the one chosen */
};

/* a combo that lists `all` by name, with a filter; `number` is what is chosen (the empty `none` = 0 cannot be chosen) */
bool pick_template(const char *id, const std::vector<PickEntry> &all, int &number, const char *none);
/* the characters that live under their number: placed NPCs, and what no placed one is of */
std::vector<PickEntry> char_entries(const MapData &map);
/* the kinds a spawner can call up: no placed NPCs */
std::vector<PickEntry> spawn_entries(const MapData &map);
std::vector<PickEntry> item_entries(const MapData &map);

/* a combo of the monster classes (Common/monster_classes.h) and none = 0; true when another was picked */
bool pick_monster_class(const char *id, int &nr);

#endif
