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
 * The field tables of the on-disk records (record_db.h): every field of
 * struct character, struct item and struct effect, in record order, from
 * data.h. A new field in data.h needs an entry here and a migration
 * (db_schema.cpp); the random-record tests catch a missing one.
 */
#ifndef OPENMERC_RECORD_FIELDS_H
#define OPENMERC_RECORD_FIELDS_H

#include <cstddef>

#include "storage/db/record_db.h"

extern const Field character_fields[];
extern const size_t character_field_count;
/* the character fields the content files hold: the first ones (the rest are state: own) */
extern const size_t character_content_field_count;

extern const Field item_record_fields[];
extern const size_t item_record_field_count;
/* the item fields the content files hold: the first ones (the rest are state: t_bought, t_sold, own) */
extern const size_t item_content_field_count;

extern const Field effect_record_fields[];
extern const size_t effect_record_field_count;

#endif
