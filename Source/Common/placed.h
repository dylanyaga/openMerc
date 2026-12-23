/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a placed thing is, for items (placed_item.h) and NPCs (placed_npc.h) alike: a kind, a place, and the values of
   its own. A rule names the fields; everything else is the kind's. */
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "Common/record_fields.h"
#include "Common/toml.h"

/* a field a placed thing may have of its own, with its bit in the record's `own` (world.db keeps the bits: never give
   one to another field) */
struct OwnField {
    const char *column;
    uint32_t bit;
};

struct PlacedRule {
    std::span<const RecordField> fields; /* the whole record */
    std::span<const char *const> place;  /* what each says itself, the kind never, in the order of the file: its kind
                                            (`temp`), x and y, which are always written, and more */
    std::span<const OwnField> own;
    const char *apart;   /* a column the thing has another way for (an item's data); empty: none */
    const char *refusal; /* said after a key that cannot be its own */

    bool is_place(const std::string &key) const;
    const OwnField *own_field(const std::string &key) const;

    /* The kind's record with the values of the file in it; the place is the file's alone. `own` gets the bits. False
       with the reason in `err`: a key that is not allowed. The columns apart are left to the caller. */
    bool fill(const TomlTable &file, const TomlTable &kind, TomlTable &whole, uint32_t &own, std::string &err) const;
    /* `whole` checked, in the order of the record's fields and without its zeros */
    bool finish(const TomlTable &whole, TomlTable &record, std::string &err) const;
    /* the other way: kind, place and own values of a record, as the file has them */
    TomlTable table(const TomlTable &record, uint32_t bits) const;

    /* the bits of the values that may be its own and are different in the two records (none and zero are the same) */
    uint32_t own_differences(const TomlTable &a, const TomlTable &b) const;
    /* the first field that is different in the two records and is always the kind's; empty: none */
    std::string kinds_difference(const TomlTable &a, const TomlTable &b) const;
};

/* Whether the file's table names a kind (`temp`), and which: 0 = none, the table is the whole record. */
int64_t placed_kind(const TomlTable &file);

/* The text of a placed thing's file. Unlike record_toml it writes zeros too: an own value may be one. */
std::string placed_toml(const std::string &comment, const TomlTable &file);

/* a table's value (0 when it has none), and one put in the place of the old */
const TomlValue &placed_value(const TomlTable &t, const std::string &key);
void set_placed_value(TomlTable &t, const std::string &key, const TomlValue &value);
TomlValue placed_number(int64_t n);
TomlValue placed_list(std::vector<TomlValue> values);
