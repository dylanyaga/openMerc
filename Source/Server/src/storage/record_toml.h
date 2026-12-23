/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * A record of the world (a template, an item, a character) as a TOML table and back, by its field table: what the content
 * files hold (content.cpp) and what the player commands show and take (app/player_commands.cpp).
 */
#ifndef OPENMERC_RECORD_TOML_H
#define OPENMERC_RECORD_TOML_H

#include <string>

#include "Common/content_read.h"
#include "Common/record_fields.h"
#include "Common/toml.h"
#include "storage/db/record_db.h"

/* every field in table order (record_toml, content_text.h, leaves the zero ones out): a string as its text up to the NUL */
TomlTable record_table(const unsigned char *rec, const Field *fs, size_t n);

/* the table's fields into <rec>, which keeps the ones the table has not got; `shape` lists the same fields for the shared
   check (check_record): false, with the reason, when one does not fit */
bool record_from_toml(const TomlTable &t, unsigned char *rec, const Field *fs, const RecordField *shape, size_t n,
                      std::string &err);

/* the same in every field: a string up to its end, and nothing said about the bytes between the fields */
bool same_record(const void *a, const void *b, const Field *fs, size_t n);

#endif
