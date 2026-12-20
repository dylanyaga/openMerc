/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The "add new loot" wizard's model, without a window: the fields of the item template it is making, starting from
   an existing template of the chosen kind, and what still stops it from being made. */
#ifndef STUDIO_LOOT_DRAFT_H
#define STUDIO_LOOT_DRAFT_H

#include <string>
#include <vector>
#include "world/loot.h"

/* a new item giver's fields, taken from template `base` without the mine walls of the one it was made from */
TomlTable loot_draft(const MapData &map, int base);
/* what is missing or wrong, in words (empty: it can be made) */
std::vector<std::string> loot_draft_problems(const MapData &map, const TomlTable &fields);

#endif
