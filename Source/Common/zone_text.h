/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A weather zone's content file: its text and its reading, as the server's dump-content and load-content (and
   Studio) do it. */
#pragma once

#include <string>
#include "Common/toml.h"
#include "Common/zone_data.h"

/* the file's text: a comment, name, effects and one list per season that has weather */
std::string zone_toml(const Zone &z);
/* Zone `id` (the number of its file name) from the file's table. False with the reason in `err`
   ("number out of range (1..65535)", "name: a text is needed", ...). */
bool zone_from_toml(const TomlTable &t, int id, Zone &z, std::string &err);
/* "NNNNN-slug.toml" */
std::string zone_file_name(const Zone &z);
