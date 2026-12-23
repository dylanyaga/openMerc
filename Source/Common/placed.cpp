/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/placed.h"

#include <algorithm>

#include "Common/content_read.h"
#include "Common/content_text.h"

namespace {

const TomlValue ZERO;

bool same_value(const TomlValue &a, const TomlValue &b)
{
    if (toml_zero(a) || toml_zero(b)) {
        return toml_zero(a) && toml_zero(b);
    }
    return a.type == b.type && a.integer == b.integer && a.string == b.string &&
           std::equal(a.array.begin(), a.array.end(), b.array.begin(), b.array.end(), same_value);
}

/* the value of a field, a zero of the field's own shape when the record has none */
TomlValue shaped_value(const TomlTable &record, const RecordField &field)
{
    TomlValue v = placed_value(record, field.column);

    if (!toml_zero(v)) {
        return v;
    }
    v = TomlValue();
    if (field.kind == Kind::str) {
        v.type = TomlValue::Type::string;
    } else if (field.kind == Kind::arr) {
        v = placed_list(std::vector<TomlValue>(field.count));
    }
    return v;
}

} // namespace

const TomlValue &placed_value(const TomlTable &t, const std::string &key)
{
    const TomlValue *v = toml_find(t, key);

    return v ? *v : ZERO;
}

void set_placed_value(TomlTable &t, const std::string &key, const TomlValue &value)
{
    for (auto &kv : t) {
        if (kv.first == key) {
            kv.second = value;
            return;
        }
    }
    t.emplace_back(key, value);
}

TomlValue placed_number(int64_t n)
{
    TomlValue v;

    v.integer = n;
    return v;
}

TomlValue placed_list(std::vector<TomlValue> values)
{
    TomlValue v;

    v.type = TomlValue::Type::array;
    v.array = std::move(values);
    return v;
}

int64_t placed_kind(const TomlTable &file)
{
    return placed_value(file, "temp").integer;
}

std::string placed_toml(const std::string &comment, const TomlTable &file)
{
    std::string out = comment.empty() ? "" : comment + "\n";

    for (const auto &[key, value] : file) {
        out += toml_line(key, value);
    }
    return out;
}

bool PlacedRule::is_place(const std::string &key) const
{
    return std::any_of(place.begin(), place.end(), [&key](const char *p) { return key == p; });
}

const OwnField *PlacedRule::own_field(const std::string &key) const
{
    const auto f = std::find_if(own.begin(), own.end(), [&key](const OwnField &o) { return key == o.column; });

    return f == own.end() ? nullptr : &*f;
}

bool PlacedRule::fill(const TomlTable &file, const TomlTable &kind, TomlTable &whole, uint32_t &bits,
                      std::string &err) const
{
    whole.clear();
    for (const auto &kv : kind) {
        if (!is_place(kv.first)) {
            whole.push_back(kv);
        }
    }
    bits = 0;
    for (const auto &[key, value] : file) {
        if (const OwnField *f = own_field(key)) {
            bits |= f->bit;
        } else if (!is_place(key)) {
            err = key + ": " + refusal;
            return false;
        }
        set_placed_value(whole, key, value);
    }
    return true;
}

bool PlacedRule::finish(const TomlTable &whole, TomlTable &record, std::string &err) const
{
    if (!check_record(whole, fields.data(), fields.size(), err)) {
        return false;
    }
    record.clear();
    for (const RecordField &f : fields) {
        const TomlValue *v = toml_find(whole, f.column);

        if (v && !toml_zero(*v)) {
            record.emplace_back(f.column, *v);
        }
    }
    return true;
}

TomlTable PlacedRule::table(const TomlTable &record, uint32_t bits) const
{
    TomlTable out;

    for (size_t i = 0; i < place.size(); i++) {
        const TomlValue &v = placed_value(record, place[i]);

        if (i < 3 || !toml_zero(v)) {
            out.emplace_back(place[i], v);
        }
    }
    for (const RecordField &field : fields) {
        if (const OwnField *f = own_field(field.column); f && (bits & f->bit)) {
            out.emplace_back(field.column, shaped_value(record, field));
        }
    }
    return out;
}

uint32_t PlacedRule::own_differences(const TomlTable &a, const TomlTable &b) const
{
    uint32_t bits = 0;

    for (const OwnField &f : own) {
        if (!same_value(placed_value(a, f.column), placed_value(b, f.column))) {
            bits |= f.bit;
        }
    }
    return bits;
}

std::string PlacedRule::kinds_difference(const TomlTable &a, const TomlTable &b) const
{
    for (const RecordField &f : fields) {
        const std::string key = f.column;

        if (!is_place(key) && key != apart && !own_field(key) &&
            !same_value(placed_value(a, key), placed_value(b, key))) {
            return key;
        }
    }
    return "";
}
