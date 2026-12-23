/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "Common/content_read.h"
#include "Common/flags.h"

#include <cstdio>

bool flatten_numbers(const TomlValue &v, std::vector<long long> &out)
{
    if (v.type == TomlValue::Type::array) {
        for (const TomlValue &e : v.array) {
            if (!flatten_numbers(e, out)) {
                return false;
            }
        }
        return true;
    }
    if (v.type != TomlValue::Type::integer) {
        return false;
    }
    out.push_back(v.integer);
    return true;
}

/* whether a number can be kept in an element of this kind (a u64 is written as its bit pattern) */
static bool elem_holds(Elem e, long long v)
{
    const int bits = (int)elem_bytes(e) * 8;
    const bool is_signed = e == Elem::i8 || e == Elem::i16 || e == Elem::i32;

    if (bits == 64) {
        return true;
    }
    return is_signed ? v >= -(1ll << (bits - 1)) && v < (1ll << (bits - 1)) : v >= 0 && v < (1ll << bits);
}

bool check_record(const TomlTable &t, const RecordField *fs, size_t n, std::string &err)
{
    for (const auto &kv : t) {
        const RecordField *f = nullptr;

        for (size_t i = 0; i < n && !f; i++) {
            if (kv.first == fs[i].column) {
                f = &fs[i];
            }
        }
        if (!f) {
            const bool tail = kv.first.size() > 5 && kv.first.compare(kv.first.size() - 5, 5, "_tail") == 0;

            err = tail ? kv.first + ": the bytes after a text's end are not kept any more: remove the key"
                       : "unknown key " + kv.first;
            return false;
        }
        const TomlValue &v = kv.second;
        size_t es = elem_bytes(f->elem), bytes = f->count * es;

        switch (f->kind) {
        case Kind::num:
            if (v.type != TomlValue::Type::integer) {
                err = kv.first + ": expected a number";
                return false;
            }
            if (!elem_holds(f->elem, v.integer)) {
                err = kv.first + ": " + std::to_string(v.integer) + " does not fit";
                return false;
            }
            if (kv.first == "flags" && (fs == character_record || fs == item_record)) {
                const unsigned long long named = fs == character_record ? CHAR_FLAGS_NAMED : ITEM_FLAGS_NAMED;

                if ((unsigned long long)v.integer & ~named) {
                    err = "flags: bits that have no name are set (" +
                          std::to_string((unsigned long long)v.integer & ~named) + ")";
                    return false;
                }
            }
            break;
        case Kind::arr: {
            std::vector<long long> all;

            if (!flatten_numbers(v, all) || v.type != TomlValue::Type::array || all.size() != f->count) {
                err = kv.first + ": expected " + std::to_string(f->count) + " numbers";
                return false;
            }
            for (long long number : all) {
                if (!elem_holds(f->elem, number)) {
                    err = kv.first + ": " + std::to_string(number) + " does not fit";
                    return false;
                }
            }
            break;
        }
        case Kind::str:
            if (v.type != TomlValue::Type::string || v.string.size() >= bytes) { /* its NUL needs room too */
                err = kv.first + ": expected a string of at most " + std::to_string(bytes - 1) + " bytes";
                return false;
            }
            if (v.string.find('\0') != std::string::npos) {
                err = kv.first + ": a text ends at its first NUL, nothing may follow";
                return false;
            }
            break;
        case Kind::raw:
            if (f->row && f->row < bytes) {
                size_t rows = bytes / f->row;

                if (v.type != TomlValue::Type::array || v.array.size() > rows) {
                    err = kv.first + ": expected at most " + std::to_string(rows) + " strings";
                    return false;
                }
                for (size_t r = 0; r < v.array.size(); r++) {
                    const TomlValue &row = v.array[r];

                    if (row.type != TomlValue::Type::string || row.string.size() > f->row) {
                        err = kv.first + ": row " + std::to_string(r) + ": expected a string of at most " +
                              std::to_string(f->row) + " bytes";
                        return false;
                    }
                    if (row.string.find_first_not_of('\0', row.string.find('\0') == std::string::npos
                                                                   ? row.string.size()
                                                                   : row.string.find('\0')) != std::string::npos) {
                        err = kv.first + ": row " + std::to_string(r) +
                              ": a text ends at its first NUL, nothing may follow";
                        return false;
                    }
                }
            } else if (v.type != TomlValue::Type::string || v.string.size() > bytes) {
                err = kv.first + ": expected a string of at most " + std::to_string(bytes) + " bytes";
                return false;
            }
            break;
        }
    }
    return true;
}

/* The rows of a chunk's list, each `width` numbers, the first two a tile in the chunk named only once, the last two
   a shift in pixels; `take` gets the tile's index and the row. A list that is not there has no rows. */
template <class Take>
static bool chunk_list(const TomlTable &t, const char *name, size_t width, std::string &err, Take &&take)
{
    const TomlValue *v = toml_find(t, name);
    std::vector<bool> named((size_t)CHUNK_TILES * CHUNK_TILES, false);

    if (!v) {
        return true;
    }
    if (v->type != TomlValue::Type::array) {
        err = std::string(name) + ": expected rows of " + std::to_string(width) + " numbers";
        return false;
    }
    for (size_t r = 0; r < v->array.size(); r++) {
        const std::string row = std::string(name) + ": row " + std::to_string(r + 1) + ": ";
        std::vector<long long> n;

        if (v->array[r].type != TomlValue::Type::array || !flatten_numbers(v->array[r], n) || n.size() != width) {
            err = row + "expected " + std::to_string(width) + " numbers";
            return false;
        }
        if (n[0] < 0 || n[0] >= CHUNK_TILES || n[1] < 0 || n[1] >= CHUNK_TILES) {
            err = row + "no such tile in a chunk (0 to 31)";
            return false;
        }
        const size_t tile = (size_t)(n[1] * CHUNK_TILES + n[0]);

        if (named[tile]) {
            err = row + "the tile has a row already";
            return false;
        }
        named[tile] = true;
        if (!elem_holds(Elem::i8, n[width - 2]) || !elem_holds(Elem::i8, n[width - 1])) {
            err = row + "a shift is -128 to 127 pixels";
            return false;
        }
        if (!take(tile, n)) {
            err = row + "no such sprite (1 to 65535)";
            return false;
        }
    }
    return true;
}

bool chunk_from_toml(const TomlTable &t, std::vector<ChunkTile> &tiles, std::string &err)
{
    static const char *const NAMES[] = {"sprite", "fsprite", "flags", "zone"};
    constexpr size_t N = (size_t)CHUNK_TILES * CHUNK_TILES;
    size_t layers = 3;

    tiles.assign(N, ChunkTile());
    for (int i = 0; i < 4; i++) {
        const TomlValue *v = toml_find(t, NAMES[i]);
        std::vector<long long> all;

        if (i == 3 && !v) {
            continue;
        }
        layers += i == 3;
        if (!v || v->type != TomlValue::Type::array || !flatten_numbers(*v, all) || all.size() != N) {
            err = std::string(NAMES[i]) + ": expected 32 rows of 32 numbers";
            return false;
        }
        for (size_t k = 0; k < N; k++) {
            unsigned long long &dest = i == 0   ? tiles[k].sprite
                                       : i == 1 ? tiles[k].fsprite
                                       : i == 2 ? tiles[k].flags
                                                : tiles[k].zone;

            dest = (unsigned long long)all[k];
            if (i == 2 && (dest & ~MAP_FLAGS_NAMED)) {
                err = "flags: tile " + std::to_string(k) + ": bits that have no name are set";
                return false;
            }
        }
    }
    for (const char *list : {"decor", "item_shift"}) {
        layers += toml_find(t, list) != nullptr;
    }
    if (t.size() != layers) {
        err = "only sprite, fsprite, flags, zone, decor and item_shift";
        return false;
    }
    return chunk_list(t, "decor", 5, err,
                      [&](size_t k, const std::vector<long long> &n) {
                          if (n[2] < 1 || n[2] > 65535) {
                              return false;
                          }
                          tiles[k].decor = (int)n[2];
                          tiles[k].decor_x = (int)n[3];
                          tiles[k].decor_y = (int)n[4];
                          return true;
                      }) &&
           chunk_list(t, "item_shift", 4, err, [&](size_t k, const std::vector<long long> &n) {
               tiles[k].item_x = (int)n[2];
               tiles[k].item_y = (int)n[3];
               return true;
           });
}

bool parse_chunk_name(const std::string &file_name, int &cx, int &cy)
{
    char rest;

    return sscanf(file_name.c_str(), "%d-%d.tom%c", &cx, &cy, &rest) == 3 && cx >= 0 && cy >= 0 && cx < CHUNK_TILES &&
           cy < CHUNK_TILES;
}
