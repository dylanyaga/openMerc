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

#include <algorithm>
#include <iterator>

#include "Common/content_read.h"
#include "Common/content_text.h"
#include "Common/flags.h"
#include "Common/itemdrivers.h"
#include "Common/record_fields.h"

namespace {

const TomlValue ZERO;

const TomlValue &value_of(const TomlTable &t, const std::string &key)
{
    const TomlValue *v = toml_find(t, key);

    return v ? *v : ZERO;
}

void set(TomlTable &t, const std::string &key, const TomlValue &value)
{
    for (auto &kv : t) {
        if (kv.first == key) {
            kv.second = value;
            return;
        }
    }
    t.emplace_back(key, value);
}

TomlValue number(int64_t n)
{
    TomlValue v;

    v.integer = n;
    return v;
}

TomlValue list(std::vector<TomlValue> values)
{
    TomlValue v;

    v.type = TomlValue::Type::array;
    v.array = std::move(values);
    return v;
}

/* data[slot], 0 when the table has none */
int64_t slot_of(const TomlTable &t, size_t slot)
{
    const TomlValue &data = value_of(t, "data");

    return slot < data.array.size() ? data.array[slot].integer : 0;
}

bool same_value(const TomlValue &a, const TomlValue &b)
{
    if (toml_zero(a) || toml_zero(b)) {
        return toml_zero(a) && toml_zero(b);
    }
    return a.type == b.type && a.integer == b.integer && a.string == b.string &&
           std::equal(a.array.begin(), a.array.end(), b.array.begin(), b.array.end(), same_value);
}

const OwnField *own_field(const std::string &key)
{
    const auto *f = std::find_if(std::begin(OWN_FIELDS), std::end(OWN_FIELDS),
                                 [&key](const OwnField &o) { return key == o.column; });

    return f == std::end(OWN_FIELDS) ? nullptr : f;
}

/* what every placed item says itself */
bool is_place(const std::string &key)
{
    return key == "temp" || key == "x" || key == "y";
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
        data.array[slot] = number(pair[1]);
    }
    return true;
}

} // namespace

int64_t placed_kind(const TomlTable &file)
{
    return value_of(file, "temp").integer;
}

uint64_t placed_flags(uint64_t flags, int64_t driver, bool active)
{
    return driver == IDR_DOOR && active ? flags & ~(uint64_t)(IF_MOVEBLOCK | IF_SIGHTBLOCK) : flags;
}

bool resolve_placed(const TomlTable &file, const TomlTable &kind, TomlTable &record, uint32_t &own, std::string &err)
{
    TomlTable whole = kind;
    std::vector<TomlValue> slots;

    own = 0;
    for (size_t s = 0; s < DATA_SLOTS; s++) {
        slots.push_back(number(slot_of(kind, s)));
    }
    TomlValue data = list(std::move(slots));

    for (const auto &[key, value] : file) {
        if (key == OWN_DATA) {
            if (!take_slots(value, data, own, err)) {
                return false;
            }
            continue;
        }
        if (const OwnField *f = own_field(key)) {
            own |= f->bit;
        } else if (!is_place(key)) {
            err = key + ": a placed item has this from its kind (what may be its own: name, reference, description, "
                        "sprite, active and own_data)";
            return false;
        }
        set(whole, key, value);
    }
    set(whole, "data", data);
    set(whole, "flags",
        number((int64_t)placed_flags((uint64_t)value_of(whole, "flags").integer, value_of(whole, "driver").integer,
                                     value_of(whole, "active").integer != 0)));
    if (!check_record(whole, item_record, std::size(item_record), err)) {
        return false;
    }
    record.clear();
    for (const RecordField &f : item_record) {
        const TomlValue *v = toml_find(whole, f.column);

        if (v && !toml_zero(*v)) {
            record.emplace_back(f.column, *v);
        }
    }
    return true;
}

TomlTable placed_table(const TomlTable &record, uint32_t own)
{
    TomlTable out;
    std::vector<TomlValue> rows;

    for (const char *key : {"temp", "x", "y"}) {
        out.emplace_back(key, value_of(record, key));
    }
    for (const RecordField &field : item_record) {
        const OwnField *f = own_field(field.column);

        if (!f || !(own & f->bit)) {
            continue;
        }
        TomlValue v = value_of(record, field.column);

        if (toml_zero(v)) { /* a zero of the field's own shape: the record may have none */
            v = TomlValue();
            if (field.kind == Kind::str) {
                v.type = TomlValue::Type::string;
            } else if (field.kind == Kind::arr) {
                v = list(std::vector<TomlValue>(field.count));
            }
        }
        out.emplace_back(field.column, v);
    }
    for (size_t s = 0; s < DATA_SLOTS; s++) {
        if (own & own_slot(s)) {
            rows.push_back(list({number((int64_t)s), number(slot_of(record, s))}));
        }
    }
    if (!rows.empty()) {
        out.emplace_back(OWN_DATA, list(std::move(rows)));
    }
    return out;
}

std::string placed_toml(const std::string &comment, const TomlTable &file)
{
    std::string out = comment.empty() ? "" : comment + "\n";

    for (const auto &[key, value] : file) {
        out += toml_line(key, value);
    }
    return out;
}

uint32_t own_differences(const TomlTable &a, const TomlTable &b)
{
    uint32_t bits = 0;

    for (const OwnField &f : OWN_FIELDS) {
        if (!same_value(value_of(a, f.column), value_of(b, f.column))) {
            bits |= f.bit;
        }
    }
    for (size_t s = 0; s < DATA_SLOTS; s++) {
        if (slot_of(a, s) != slot_of(b, s)) {
            bits |= own_slot(s);
        }
    }
    return bits;
}

std::string kinds_difference(const TomlTable &a, const TomlTable &b)
{
    for (const RecordField &f : item_record) {
        const std::string key = f.column;

        if (!is_place(key) && key != "data" && !own_field(key) && !same_value(value_of(a, key), value_of(b, key))) {
            return key;
        }
    }
    return "";
}
