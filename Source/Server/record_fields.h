/*
 * The field tables of the on-disk records (record_db.h): every field of
 * struct character and struct item, in record order, generated from
 * data.h. A new field in data.h needs an entry here and a migration
 * (db_schema.cpp); the random-record tests catch a missing one.
 */
#ifndef OPENMERC_RECORD_FIELDS_H
#define OPENMERC_RECORD_FIELDS_H

#include <cstddef>

#include "record_db.h"

extern const Field character_fields[];
extern const size_t character_field_count;

extern const Field item_record_fields[];
extern const size_t item_record_field_count;

#endif
