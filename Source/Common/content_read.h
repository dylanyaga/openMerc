/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The rules the server's load-content applies to a content file, so the editor refuses what the server would refuse
   (a string too long, a key it does not know, a layer of the wrong shape). */
#pragma once

#include <string>
#include <vector>
#include "Common/content_text.h"
#include "Common/record_fields.h"
#include "Common/toml.h"

/* Does record table `t` fit the fields `fs[0..n)`? False with the reason in `err` ("unknown key x", "x: expected a
   number", "x: expected 30 numbers", "x: expected a string of at most 40 bytes", ...). */
bool check_record(const TomlTable &t, const RecordField *fs, size_t n, std::string &err);

/* all the integers of a (nested) array in order; false when something else is in it */
bool flatten_numbers(const TomlValue &v, std::vector<long long> &out);

/* A map chunk's table: the layers sprite, fsprite and flags (each 32 rows of 32 numbers) and, optionally, zone and the
   lists decor and item_shift (content_text.h), and nothing else. `tiles` gets 32 x 32 tiles, row by row (index y * 32 + x). Errors as load-content words them
   ("sprite: expected 32 rows of 32 numbers", "only sprite, fsprite, flags, zone, decor and item_shift"). */
bool chunk_from_toml(const TomlTable &t, std::vector<ChunkTile> &tiles, std::string &err);
/* "CC-RR.toml" to the chunk's column and row (0..31); false for any other name */
bool parse_chunk_name(const std::string &file_name, int &cx, int &cy);
