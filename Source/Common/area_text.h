/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The areas file: its text and its reading, as dump-content and load-content (and Studio) do it. */
#pragma once

#include <string>
#include <vector>
#include "Common/area_data.h"
#include "Common/toml.h"

/* the file's text: a comment, then one row [x from, y from, x to, y to, "name", how] per area */
std::string areas_toml(const std::vector<Area> &areas);
/* the areas of a file's table, inside a map of `size` x `size` tiles; false with the reason in `err` */
bool areas_from_toml(const TomlTable &t, int size, std::vector<Area> &out, std::string &err);
