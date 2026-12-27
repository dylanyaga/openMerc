/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The text of the server's content files (Server/content: what dump-content writes and load-content reads), so the
   server and the editor write one format: a record file (one TOML table, `key = value` with the key padded to 19
   columns, a zero field left out), a map chunk, and the file names made from a record's name. */
#pragma once

#include <functional>
#include <string>
#include "Common/toml.h"

/* a zero number, an empty string, an array of those */
bool toml_zero(const TomlValue &v);

/* a value as a content file holds it: an array of rows has a line for each */
std::string toml_value_text(const TomlValue &v);

/* a line of a record file: "key                 = value" and the end of the line */
std::string toml_line(const std::string &key, const TomlValue &v);

/* A record file's text: `comment` (a line starting with #, or empty) then the table's fields in its order. A zero
   field is left out, except `used`. An array of numbers or strings is one line, an array of rows one row a line. */
std::string record_toml(const std::string &comment, const TomlTable &table);

/* the file name part made from a record's name: lower case letters and digits, other runs as "-", at most 30
   characters, "unnamed" for none ("Fire in Bowl" -> "fire-in-bowl") */
std::string content_slug(const std::string &name);
/* "NNNN-slug.toml": the number in `width` digits, then the slug of the name */
std::string content_file_name(int width, int number, const std::string &name);

/* one map tile as a chunk file holds it */
struct ChunkTile {
    unsigned long long sprite = 0, fsprite = 0, flags = 0, zone = 0;
    int decor = 0;                /* the decoration's sprite, 0 = none */
    int decor_x = 0, decor_y = 0; /* how far it is moved from the tile's own place: pixels right and down */
    int item_x = 0, item_y = 0;   /* the same for whatever item is on the tile (a table's: up) */
};

constexpr int CHUNK_TILES = 32; /* a chunk is 32 x 32 tiles */

/* The text of the map chunk (cx, cy): the layers sprite, fsprite, flags and, when some tile has a zone, zone; then, when
   some tile has one, the lists `decor` (a row x, y, sprite, right, down for each decoration; x and y inside the chunk) and
   `item_shift` (x, y, right, down). tile(x, y) gives the tile at x, y inside the chunk (0..31). `empty` tells that every
   value is zero (the chunk has no file). */
std::string chunk_toml(int cx, int cy, const std::function<ChunkTile(int, int)> &tile, bool &empty);
/* "CC-RR.toml" */
std::string chunk_file_name(int cx, int cy);
