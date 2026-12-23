/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The server's record files (items/, item_templates/, char_templates/: one TOML table per record, the
   keys in the record's field order, a zero field left out) read and written in exactly the form
   dump-content writes them, and the field lists of the character and item records. */
#ifndef STUDIO_RECORD_FILE_H
#define STUDIO_RECORD_FILE_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "Common/record_fields.h"
#include "Common/record_fields.h"
#include "Common/toml.h"

struct RecordFile {
    std::string comment; /* the first line when it is a comment ("# item 3 at 808,791"), else empty */
    TomlTable table;
};

/* reads a file; false with a message naming it. With `fields` the table must also fit them as the server's
   load-content demands (Common/content_read.h: no unknown key, numbers where numbers go, strings that fit). */
bool read_record(const std::string &path, RecordFile &out, std::string &err, const RecordField *fields = nullptr,
                 size_t count = 0);
/* the file's text: the comment line, then `key = value` lines (zero fields left out, except `used`) */
std::string record_text(const RecordFile &r);
/* whether two records are written alike (a zero field is as good as none) */
bool same_record(const TomlTable &a, const TomlTable &b);
/* the file name part the server makes from a record's name: "Fire in Bowl" -> "fire-in-bowl" */
std::string record_slug(const std::string &name);
/* a zero number, an empty string, an array of those */
bool is_zero_value(const TomlValue &v);

/* the table's fields */
const TomlValue *table_find(const TomlTable &t, const std::string &key);
int64_t table_int(const TomlTable &t, const std::string &key, int64_t fallback = 0);
std::string table_string(const TomlTable &t, const std::string &key);
/* the first number of an array field (sprite[0]), or the number itself */
int64_t table_first(const TomlTable &t, const std::string &key, int64_t fallback = 0);
void table_set(TomlTable &t, const std::string &key, const TomlValue &value);
TomlValue int_value(int64_t n);
TomlValue string_value(const std::string &s);

/* a record's fields, in order, from the shared field list (Common/record_fields.h) */
struct Schema {
    std::vector<std::string> order;         /* the keys in file order */
    std::map<std::string, TomlValue> shape; /* a zero value of each key: the kind and the array's length */

    Schema() = default;
    template <size_t N> explicit Schema(const RecordField (&fields)[N]) : Schema(fields, N)
    {}
    Schema(const RecordField *fields, size_t n);
    int index_of(const std::string &key) const;
    /* a zero value of the key's shape (an integer when unknown) */
    TomlValue zero_for(const std::string &key) const;
    /* puts the table's keys in file order (unknown keys stay last, in their order) */
    void sort(TomlTable &t) const;

  private:
    std::map<std::string, int> position;
};

#endif
