/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What every "add a new ..." wizard that makes an item template does to the draft, without a window. */
#ifndef STUDIO_ITEM_DRAFT_H
#define STUDIO_ITEM_DRAFT_H

#include <string>
#include <vector>
#include "world/art_library.h"
#include "world/map_data.h"

/* the item templates (indices into map.item_templates) of an item driver, by number: what a new one can start from */
std::vector<int> bases_of_driver(const MapData &map, int driver);
/* the name, the name in running text (the name in lower case) and the description */
void set_draft_text(TomlTable &fields, const std::string &name, const std::string &description);
/* whether a character can walk over it */
bool draft_blocks(const TomlTable &fields);
void set_draft_blocks(TomlTable &fields, bool blocks);
/* gives the draft the added art's picture: a pair goes to the two pictures, an animation also sets the status */
void apply_art(TomlTable &fields, const Art &art);
/* adds what every new item needs and lacks: a name, a picture */
void add_look_problems(const TomlTable &fields, std::vector<std::string> &out);

#endif
