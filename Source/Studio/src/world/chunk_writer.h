/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Writing a map chunk as the server's dump-content does (Server/src/storage/content.cpp), byte for byte,
   so a git diff of the content folder shows only what was edited. */
#ifndef STUDIO_CHUNK_WRITER_H
#define STUDIO_CHUNK_WRITER_H

#include <string>
#include "world/map_data.h"

/* the text of chunk (cx, cy); empty = true when every layer is zero (such a chunk has no file) */
std::string chunk_text(const MapData &map, int cx, int cy, bool &empty);

/* writes <dir>/map/CC-RR.toml (through a temporary file), or removes the file of an empty chunk */
bool save_chunk(const MapData &map, const std::string &dir, int cx, int cy, std::string &err);

#endif
