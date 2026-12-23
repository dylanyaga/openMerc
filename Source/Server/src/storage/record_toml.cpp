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
 * A record of the world as TOML and back (record_toml.h).
 */
#include <cstring>
#include <vector>

#include "storage/record_toml.h"

namespace {

size_t trimmed(const unsigned char *p, size_t n)
{
    while (n && p[n - 1] == 0) {
        n--;
    }
    return n;
}

} // namespace

TomlTable record_table(const unsigned char *rec, const Field *fs, size_t n)
{
    TomlTable out;

    for (size_t i = 0; i < n; i++) {
        const Field &f = fs[i];
        const unsigned char *p = rec + f.offset;
        size_t es = elem_size(f.elem), count = f.size / es;
        TomlValue v;

        switch (f.kind) {
        case Kind::num:
            v.integer = get_elem(p, f.elem);
            break;
        case Kind::arr: {
            size_t per = f.row_bytes ? f.row_bytes / es : count;

            v.type = TomlValue::Type::array;
            for (size_t r = 0; r < (per < count ? count / per : 1); r++) {
                TomlValue row;

                row.type = TomlValue::Type::array;
                for (size_t k = 0; k < (per < count ? per : count); k++) {
                    TomlValue e;

                    e.integer = get_elem(p + ((per < count ? r * per : 0) + k) * es, f.elem);
                    row.array.push_back(e);
                }
                if (per < count) {
                    v.array.push_back(row);
                } else {
                    v = row;
                }
            }
            break;
        }
        case Kind::str: {
            v.type = TomlValue::Type::string;
            v.string.assign((const char *)p, strnlen((const char *)p, f.size));
            out.emplace_back(f.column, v);
            continue;
        }
        case Kind::raw:
            v.type = TomlValue::Type::string;
            if (f.row_bytes && f.row_bytes < f.size) {
                v.type = TomlValue::Type::array;
                for (size_t r = 0; r < f.size / f.row_bytes; r++) {
                    const unsigned char *row = p + r * f.row_bytes;
                    TomlValue s;

                    s.type = TomlValue::Type::string;
                    s.string.assign((const char *)row, trimmed(row, f.row_bytes));
                    v.array.push_back(s);
                }
            } else {
                v.string.assign((const char *)p, trimmed(p, f.size));
            }
            break;
        }
        out.emplace_back(f.column, v);
    }
    return out;
}

bool record_from_toml(const TomlTable &t, unsigned char *rec, const Field *fs, const RecordField *shape, size_t n,
                      std::string &err)
{
    if (!check_record(t, shape, n, err)) {
        return false;
    }
    for (const auto &kv : t) {
        const Field *f = nullptr;

        for (size_t i = 0; i < n && !f; i++) {
            if (kv.first == fs[i].column) {
                f = &fs[i];
            }
        }
        if (!f) {
            continue;
        }
        const TomlValue &v = kv.second;
        unsigned char *p = rec + f->offset;
        size_t es = elem_size(f->elem), count = f->size / es;

        switch (f->kind) {
        case Kind::num:
            put_elem(p, f->elem, v.integer);
            break;
        case Kind::arr: {
            std::vector<long long> all;

            flatten_numbers(v, all);
            for (size_t i = 0; i < count; i++) {
                put_elem(p + i * es, f->elem, all[i]);
            }
            break;
        }
        case Kind::str:
            memset(p, 0, f->size); /* nothing stays behind a shorter text */
            memcpy(p, v.string.data(), v.string.size());
            break;
        case Kind::raw:
            memset(p, 0, f->size);
            if (f->row_bytes && f->row_bytes < f->size) {
                for (size_t r = 0; r < v.array.size(); r++) {
                    memcpy(p + r * f->row_bytes, v.array[r].string.data(), v.array[r].string.size());
                }
            } else {
                memcpy(p, v.string.data(), v.string.size());
            }
            break;
        }
    }
    return true;
}

bool same_record(const void *a, const void *b, const Field *fs, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const char *x = (const char *)a + fs[i].offset, *y = (const char *)b + fs[i].offset;

        if (fs[i].kind == Kind::str ? strncmp(x, y, fs[i].size) != 0 : memcmp(x, y, fs[i].size) != 0) {
            return false;
        }
    }
    return true;
}
