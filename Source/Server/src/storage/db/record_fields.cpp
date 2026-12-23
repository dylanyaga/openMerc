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
 * The field tables (record_fields.h).
 */
#include <cstddef>

#include "Common/record_fields.h"
#include "storage/db/record_fields.h"
#include "core/server.h"

#define FX(f) offsetof(struct effect, f), sizeof(((struct effect *)0)->f)

/* the character and item tables from the lists in Common/record_fields.h, each size checked against the struct */
#define FIELD(type, column, member, kind, elem, count, row)                                                            \
    {#column,    offsetof(struct type, member), sizeof(((struct type *)0)->member), Kind::kind,                        \
     Elem::elem, (row) * elem_bytes(Elem::elem)},
#define CHARACTER_FIELD(...) FIELD(character, __VA_ARGS__)
#define ITEM_FIELD(...)      FIELD(item, __VA_ARGS__)
#define SIZE_CHECK(type, column, member, kind, elem, count, row)                                                       \
    static_assert(sizeof(((struct type *)0)->member) == (count) * elem_bytes(Elem::elem), #type "." #column);
#define CHARACTER_CHECK(...) SIZE_CHECK(character, __VA_ARGS__)
#define ITEM_CHECK(...)      SIZE_CHECK(item, __VA_ARGS__)

#define CHARACTER_LAYOUT_ROW CHARACTER_CHECK
CHARACTER_FIELDS(CHARACTER_CHECK)
#undef CHARACTER_LAYOUT_ROW
CHARACTER_STATE_FIELDS(CHARACTER_CHECK)
ITEM_FIELDS(ITEM_CHECK)
ITEM_STATE_FIELDS(ITEM_CHECK)

#define ONE_FIELD(...) +1

/* of both tables the content's fields first, then the ones that are only state */
#define CHARACTER_LAYOUT_ROW CHARACTER_FIELD
const Field character_fields[] = {CHARACTER_FIELDS(CHARACTER_FIELD) CHARACTER_STATE_FIELDS(CHARACTER_FIELD)};
#undef CHARACTER_LAYOUT_ROW
const size_t character_field_count = count(character_fields);
#define CHARACTER_LAYOUT_ROW ONE_FIELD
const size_t character_content_field_count = 0 CHARACTER_FIELDS(ONE_FIELD);
#undef CHARACTER_LAYOUT_ROW

const Field item_record_fields[] = {ITEM_FIELDS(ITEM_FIELD) ITEM_STATE_FIELDS(ITEM_FIELD)};
const size_t item_record_field_count = count(item_record_fields);
const size_t item_content_field_count = 0 ITEM_FIELDS(ONE_FIELD);

const Field effect_record_fields[] = {
        {"used", FX(used), Kind::num, Elem::u8, 0},  {"flags", FX(flags), Kind::num, Elem::u8, 0},
        {"type", FX(type), Kind::num, Elem::u8, 0},  {"duration", FX(duration), Kind::num, Elem::u32, 0},
        {"data", FX(data), Kind::arr, Elem::u32, 0},
};
const size_t effect_record_field_count = count(effect_record_fields);
