/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A placed item as its content file holds it: a kind (an item template, by number), a place, and the values of its own.
   Everything else is the kind's, so a change of the kind reaches all that are placed. The server's load-content and
   dump-content and Studio share the rule: what may be its own, and how kind and own values make the whole record.

       temp                = 81
       x                   = 538
       y                   = 509
       description         = "Cloth Armor Shop"
       own_data            = [
         [0, 5],
       ]

   A key that is there is the item's own, though it may say the same as the kind; `own_data` has a row (slot, value) for
   each data slot of its own. A file without `temp` is a thing without a kind: the whole record. */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "Common/toml.h"

/* the fields a placed item may have of its own, each with its bit in the record's `own` */
struct OwnField {
    const char *column;
    uint32_t bit;
};
inline constexpr uint32_t OWN_NAME = 1u << 0, OWN_REFERENCE = 1u << 1, OWN_DESCRIPTION = 1u << 2, OWN_SPRITE = 1u << 3,
                          OWN_ACTIVE = 1u << 4;
inline constexpr OwnField OWN_FIELDS[] = {{"name", OWN_NAME},
                                          {"reference", OWN_REFERENCE},
                                          {"description", OWN_DESCRIPTION},
                                          {"sprite", OWN_SPRITE},
                                          {"active", OWN_ACTIVE}};

inline constexpr size_t DATA_SLOTS = 10;
/* the bit of data[slot] */
constexpr uint32_t own_slot(size_t slot)
{
    return 1u << (5 + slot);
}

/* the key of the rows of data slots in the file */
inline constexpr const char *OWN_DATA = "own_data";

/* Whether the file's table names a kind (`temp`), and which: 0 = none, the table is the whole record. */
int64_t placed_kind(const TomlTable &file);

/* The whole record of a placed item from its file's table and its kind's record, in the order of the record's fields, and
   which values are its own. False with the reason in `err`: a key that cannot be its own, a value that does not fit, a
   data slot that is not there or named twice. */
bool resolve_placed(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own, std::string &err);

/* the other way: the file's table (kind, place, own values) of a record; `own` as resolve_placed gave it */
TomlTable placed_table(const TomlTable &record, uint32_t own);

/* The text of a placed item's file. Unlike record_toml it writes zeros too: an own value may be one. */
std::string placed_toml(const std::string &comment, const TomlTable &file);

/* the bits of the values that may be an item's own and are different in the two records (none and zero are the same) */
uint32_t own_differences(const TomlTable &a, const TomlTable &b);

/* the first field that is different in the two records and is always the kind's (not the place either); empty: none */
std::string kinds_difference(const TomlTable &a, const TomlTable &b);

/* An open door lets through what a closed one stops: `flags` of an item record of this driver and `active`. */
uint64_t placed_flags(uint64_t flags, int64_t driver, bool active);
