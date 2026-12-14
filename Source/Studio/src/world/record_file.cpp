/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "world/record_file.h"
#include "Common/content_read.h"

#include "Common/content_text.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

bool is_zero_value(const TomlValue &v)
{
    return toml_zero(v);
}

bool read_record(const std::string &path, RecordFile &out, std::string &err, const RecordField *fields, size_t count)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    std::string why;

    if (!f) {
        err = path + ": cannot read";
        return false;
    }
    ss << f.rdbuf();
    const std::string text = ss.str();

    out = RecordFile();
    if (!text.empty() && text[0] == '#') {
        out.comment = text.substr(0, text.find('\n'));
    }
    if (!toml_parse(text, out.table, why)) {
        err = path + ": " + why;
        return false;
    }
    if (fields && !check_record(out.table, fields, count, why)) {
        err = path + ": " + why;
        return false;
    }
    return true;
}

std::string record_text(const RecordFile &r)
{
    return record_toml(r.comment, r.table);
}

std::string record_slug(const std::string &name)
{
    return content_slug(name);
}

const TomlValue *table_find(const TomlTable &t, const std::string &key)
{
    return toml_find(t, key);
}

int64_t table_int(const TomlTable &t, const std::string &key, int64_t fallback)
{
    const TomlValue *v = toml_find(t, key);

    return v && v->type == TomlValue::Type::integer ? v->integer : fallback;
}

std::string table_string(const TomlTable &t, const std::string &key)
{
    const TomlValue *v = toml_find(t, key);

    return v && v->type == TomlValue::Type::string ? v->string : "";
}

int64_t table_first(const TomlTable &t, const std::string &key, int64_t fallback)
{
    const TomlValue *v = toml_find(t, key);

    if (v && v->type == TomlValue::Type::array && !v->array.empty() && v->array[0].type == TomlValue::Type::integer) {
        return v->array[0].integer;
    }
    return v && v->type == TomlValue::Type::integer ? v->integer : fallback;
}

void table_set(TomlTable &t, const std::string &key, const TomlValue &value)
{
    for (auto &kv : t) {
        if (kv.first == key) {
            kv.second = value;
            return;
        }
    }
    t.emplace_back(key, value);
}

TomlValue int_value(int64_t n)
{
    TomlValue v;

    v.integer = n;
    return v;
}

TomlValue string_value(const std::string &s)
{
    TomlValue v;

    v.type = TomlValue::Type::string;
    v.string = s;
    return v;
}

Schema::Schema(const RecordField *fields, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const RecordField &f = fields[i];
        TomlValue v;

        switch (f.kind) {
        case Kind::num:
            break;
        case Kind::arr: {
            const size_t rows = f.row && f.row < f.count ? f.count / f.row : 1,
                         per = f.row && f.row < f.count ? f.row : f.count;

            v.type = TomlValue::Type::array;
            for (size_t r = 0; r < rows; r++) {
                TomlValue row;

                row.type = TomlValue::Type::array;
                row.array.assign(per, TomlValue());
                if (rows > 1) {
                    v.array.push_back(row);
                } else {
                    v = row;
                }
            }
            break;
        }
        case Kind::str:
            v.type = TomlValue::Type::string;
            break;
        case Kind::raw:
            v.type = TomlValue::Type::string;
            if (f.row && f.row < f.count) {
                v.type = TomlValue::Type::array;
                TomlValue s;

                s.type = TomlValue::Type::string;
                v.array.assign(f.count / f.row, s);
            }
            break;
        }
        order.push_back(f.column);
        shape[f.column] = v;
        if (f.kind == Kind::str) {
            TomlValue tail;

            tail.type = TomlValue::Type::string;
            order.push_back(std::string(f.column) + "_tail");
            shape[order.back()] = tail;
        }
    }
    for (size_t i = 0; i < order.size(); i++) {
        position[order[i]] = (int)i;
    }
}

int Schema::index_of(const std::string &key) const
{
    auto it = position.find(key);

    return it == position.end() ? -1 : it->second;
}

TomlValue Schema::zero_for(const std::string &key) const
{
    auto it = shape.find(key);

    return it == shape.end() ? TomlValue() : it->second;
}

void Schema::sort(TomlTable &t) const
{
    std::stable_sort(t.begin(), t.end(), [&](const auto &a, const auto &b) {
        const int ia = index_of(a.first), ib = index_of(b.first);

        return (ia < 0 ? 1 << 30 : ia) < (ib < 0 ? 1 << 30 : ib);
    });
}
