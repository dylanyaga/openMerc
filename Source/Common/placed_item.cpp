/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/placed_item.h"

#include "Common/content_read.h"
#include "Common/flags.h"
#include "Common/itemdrivers.h"
#include "Common/record_fields.h"

namespace {

const char *const PLACE[] = {"temp", "x", "y"};

const PlacedRule ITEM_RULE = {item_record, PLACE, OWN_FIELDS, "data",
                              "a placed item has this from its kind (what may be its own: name, reference, "
                              "description, sprite, active and own_data)"};

/* data[slot], 0 when the table has none */
int64_t slot_of(const TomlTable &t, size_t slot)
{
    const TomlValue &data = placed_value(t, "data");

    return slot < data.array.size() ? data.array[slot].integer : 0;
}

/* the rows of own_data into the record's data */
bool take_slots(const TomlValue &rows, TomlValue &data, uint32_t &own, std::string &err)
{
    if (rows.type != TomlValue::Type::array) {
        err = std::string(OWN_DATA) + ": expected rows of a slot and its value";
        return false;
    }
    for (const TomlValue &row : rows.array) {
        std::vector<long long> pair;

        if (row.type != TomlValue::Type::array || !flatten_numbers(row, pair) || pair.size() != 2) {
            err = std::string(OWN_DATA) + ": expected rows of a slot and its value";
            return false;
        }
        if (pair[0] < 0 || pair[0] >= (long long)DATA_SLOTS) {
            err = std::string(OWN_DATA) + ": there is no slot " + std::to_string(pair[0]);
            return false;
        }
        const size_t slot = (size_t)pair[0];

        if (own & own_slot(slot)) {
            err = std::string(OWN_DATA) + ": slot " + std::to_string(slot) + " is there twice";
            return false;
        }
        own |= own_slot(slot);
        data.array[slot] = placed_number(pair[1]);
    }
    return true;
}

} // namespace

uint64_t placed_flags(uint64_t flags, int64_t driver, bool active)
{
    return driver == IDR_DOOR && active ? flags & ~(uint64_t)(IF_MOVEBLOCK | IF_SIGHTBLOCK) : flags;
}

bool resolve_placed(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own, std::string &err)
{
    TomlTable fields, whole;
    TomlValue rows = placed_list({});
    std::vector<TomlValue> slots;

    for (const auto &[key, value] : file) {
        if (key == OWN_DATA) {
            rows = value;
        } else {
            fields.emplace_back(key, value);
        }
    }
    for (size_t s = 0; s < DATA_SLOTS; s++) {
        slots.push_back(placed_number(slot_of(kind, s)));
    }
    TomlValue data = placed_list(std::move(slots));

    if (!ITEM_RULE.fill(fields, kind, whole, own, err) || !take_slots(rows, data, own, err)) {
        return false;
    }
    set_placed_value(whole, "data", data);
    set_placed_value(whole, "flags",
                     placed_number((int64_t)placed_flags((uint64_t)placed_value(whole, "flags").integer,
                                                         placed_value(whole, "driver").integer,
                                                         placed_value(whole, "active").integer != 0)));
    return ITEM_RULE.finish(whole, record, err);
}

TomlTable placed_table(const TomlTable &record, uint32_t own)
{
    TomlTable out = ITEM_RULE.table(record, own);
    std::vector<TomlValue> rows;

    for (size_t s = 0; s < DATA_SLOTS; s++) {
        if (own & own_slot(s)) {
            rows.push_back(placed_list({placed_number((int64_t)s), placed_number(slot_of(record, s))}));
        }
    }
    if (!rows.empty()) {
        out.emplace_back(OWN_DATA, placed_list(std::move(rows)));
    }
    return out;
}

uint32_t own_differences(const TomlTable &a, const TomlTable &b)
{
    uint32_t bits = ITEM_RULE.own_differences(a, b);

    for (size_t s = 0; s < DATA_SLOTS; s++) {
        if (slot_of(a, s) != slot_of(b, s)) {
            bits |= own_slot(s);
        }
    }
    return bits;
}

std::string kinds_difference(const TomlTable &a, const TomlTable &b)
{
    return ITEM_RULE.kinds_difference(a, b);
}
