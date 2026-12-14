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

#include "Common/content_text.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace {

TomlValue zero_like(const TomlValue &v)
{
    TomlValue z;

    z.type = v.type;
    if (v.type == TomlValue::Type::array) {
        for (const TomlValue &e : v.array) {
            z.array.push_back(zero_like(e));
        }
    }
    return z;
}

} // namespace

bool is_zero_value(const TomlValue &v)
{
    return toml_zero(v);
}

bool read_record(const std::string &path, RecordFile &out, std::string &err)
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

void Schema::learn(const TomlTable &t)
{
    const std::string *before = nullptr;

    for (const auto &kv : t) {
        auto it = shape.find(kv.first);

        if (it == shape.end()) {
            seen.push_back(kv.first);
            shape[kv.first] = zero_like(kv.second);
        } else if (it->second.type == TomlValue::Type::array && kv.second.type == TomlValue::Type::array &&
                   kv.second.array.size() > it->second.array.size()) {
            it->second = zero_like(kv.second);
        }
        if (before) {
            std::vector<std::string> &next = after[*before];

            if (std::find(next.begin(), next.end(), kv.first) == next.end()) {
                next.push_back(kv.first);
            }
        }
        before = &kv.first;
    }
}

void Schema::finish()
{
    std::map<std::string, int> waiting; /* how many keys must come first */
    std::map<std::string, int> first;

    for (size_t i = 0; i < seen.size(); i++) {
        first[seen[i]] = (int)i;
        waiting[seen[i]];
    }
    for (const auto &kv : after) {
        for (const std::string &k : kv.second) {
            waiting[k]++;
        }
    }
    order.clear();
    std::vector<std::string> ready;

    for (const std::string &k : seen) {
        if (waiting[k] == 0) {
            ready.push_back(k);
        }
    }
    while (!ready.empty()) {
        auto best = std::min_element(ready.begin(), ready.end(),
                                     [&](const std::string &a, const std::string &b) { return first[a] < first[b]; });
        const std::string k = *best;

        ready.erase(best);
        order.push_back(k);
        for (const std::string &n : after[k]) {
            if (--waiting[n] == 0) {
                ready.push_back(n);
            }
        }
    }
    for (const std::string &k : seen) { /* keys in a loop (files that disagree) go last */
        if (std::find(order.begin(), order.end(), k) == order.end()) {
            order.push_back(k);
        }
    }
    position.clear();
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
