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
 * The map in world.db (map_db.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/map_db.h"
#include "core/server.h"
#include "app/game_log.h"

namespace {

struct MapField {
    const char *column;
    size_t offset;
    Elem elem;
};

#define MF(f) #f, offsetof(struct map, f)

/* every field of struct map, in record order */
const MapField fields[] = {
        {MF(sprite), Elem::u16}, {MF(fsprite), Elem::u16}, {MF(ch), Elem::u32},     {MF(to_ch), Elem::u32},
        {MF(it), Elem::u32},     {MF(dlight), Elem::u16},  {MF(light), Elem::i16},  {MF(zone), Elem::u16},
        {MF(decor), Elem::u16},  {MF(decor_x), Elem::i8},  {MF(decor_y), Elem::i8}, {MF(item_x), Elem::i8},
        {MF(item_y), Elem::i8},  {MF(flags), Elem::u64},
};

#undef MF

const int NFIELDS = (int)(sizeof(fields) / sizeof(fields[0]));
const int CHUNKS_X = MAPX / MAP_CHUNK, CHUNKS_Y = MAPY / MAP_CHUNK;
const size_t TILES = MAP_CHUNK * MAP_CHUNK;
const size_t ROW_BYTES = MAP_CHUNK * sizeof(struct map); /* one row of a chunk */
const size_t CHUNK_BYTES = TILES * sizeof(struct map);

static_assert(MAPX % MAP_CHUNK == 0 && MAPY % MAP_CHUNK == 0, "the map must be whole chunks");

unsigned char *map_bytes(void)
{
    return (unsigned char *)game().world.map.data();
}

/* the byte offset of row r (0..31) of chunk (cx, cy) in the map */
size_t row_offset(int cx, int cy, int r)
{
    return ((size_t)(cy * MAP_CHUNK + r) * MAPX + (size_t)cx * MAP_CHUNK) * sizeof(struct map);
}

/* the chunk's tiles, row after row */
std::vector<unsigned char> gather(const unsigned char *base, int cx, int cy)
{
    std::vector<unsigned char> out(CHUNK_BYTES);

    for (int r = 0; r < MAP_CHUNK; r++) {
        memcpy(out.data() + r * ROW_BYTES, base + row_offset(cx, cy, r), ROW_BYTES);
    }
    return out;
}

bool all_zero(const std::vector<unsigned char> &v)
{
    for (unsigned char c : v) {
        if (c) {
            return false;
        }
    }
    return true;
}

/* one field's column from a gathered chunk: 1024 values, little-endian */
std::vector<unsigned char> column(const unsigned char *tiles, const MapField &f)
{
    size_t es = elem_size(f.elem);
    std::vector<unsigned char> out(TILES * es);

    for (size_t t = 0; t < TILES; t++) {
        memcpy(out.data() + t * es, tiles + t * sizeof(struct map) + f.offset, es); /* x86: little-endian */
    }
    return out;
}

} // namespace

void map_stored_bytes(const struct map &m, std::string &out)
{
    for (const MapField &f : fields) {
        out.append((const char *)&m + f.offset, elem_size(f.elem));
    }
}

MapTable::MapTable() : copy_(MAPSIZE)
{}

bool MapTable::write(Db &db, const Change *begin, const Change *end) const
{
    Stmt del(db, "DELETE FROM map_chunks WHERE cx=? AND cy=?");
    Stmt ins(db,
             "INSERT INTO map_chunks (cx, cy, sprite, fsprite, ch, to_ch, it, dlight, light, zone, decor, decor_x, "
             "decor_y, item_x, item_y, flags) "
             "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(cx, cy) DO UPDATE SET "
             "sprite=excluded.sprite, fsprite=excluded.fsprite, ch=excluded.ch, to_ch=excluded.to_ch, "
             "it=excluded.it, dlight=excluded.dlight, light=excluded.light, zone=excluded.zone, decor=excluded.decor, "
             "decor_x=excluded.decor_x, decor_y=excluded.decor_y, item_x=excluded.item_x, item_y=excluded.item_y, "
             "flags=excluded.flags");

    for (const Change *c = begin; c < end; c++) {
        int64_t cx = (int64_t)(c->id % CHUNKS_X), cy = (int64_t)(c->id / CHUNKS_X);

        if (c->bytes.empty()) {
            del.reset();
            if (!del.bind(1, cx).bind(2, cy).run()) {
                return false;
            }
            continue;
        }
        ins.reset();
        ins.bind(1, cx).bind(2, cy);
        for (int i = 0; i < NFIELDS; i++) {
            std::vector<unsigned char> col = column(c->bytes.data(), fields[i]);

            ins.bind_blob(3 + i, col.data(), col.size());
        }
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

bool MapTable::save_all(Db &db)
{
    std::vector<Change> all;

    if (!db.exec("DELETE FROM map_chunks")) {
        return false;
    }
    for (int cy = 0; cy < CHUNKS_Y; cy++) {
        for (int cx = 0; cx < CHUNKS_X; cx++) {
            std::vector<unsigned char> tiles = gather(map_bytes(), cx, cy);

            if (!all_zero(tiles)) {
                all.push_back({this, (size_t)(cy * CHUNKS_X + cx), std::move(tiles)});
            }
        }
    }
    if (!write(db, all.data(), all.data() + all.size())) {
        return false;
    }
    memcpy(copy_.data(), map_bytes(), MAPSIZE);
    return true;
}

int MapTable::load_all(Db &db, size_t *rows)
{
    unsigned char *base = map_bytes();
    size_t n = 0;

    {
        Stmt c(db, "SELECT count(*) FROM map_chunks");

        if (!c.step()) {
            return -1;
        }
        if (c.int64(0) == 0) {
            return 0;
        }
    }
    Stmt st(db, "SELECT cx, cy, sprite, fsprite, ch, to_ch, it, dlight, light, zone, decor, decor_x, decor_y, item_x, "
                "item_y, flags FROM map_chunks");
    memset(base, 0, MAPSIZE);
    while (st.step()) {
        int cx = st.integer(0), cy = st.integer(1);

        if (cx < 0 || cx >= CHUNKS_X || cy < 0 || cy >= CHUNKS_Y) {
            xlog("ERROR: database %s: map chunk %d,%d out of range", db.path().c_str(), cx, cy);
            return -1;
        }
        for (int i = 0; i < NFIELDS; i++) {
            size_t es = elem_size(fields[i].elem);
            const unsigned char *v = (const unsigned char *)st.blob(2 + i);

            if (st.bytes(2 + i) != TILES * es) {
                xlog("ERROR: database %s: map chunk %d,%d column %s: %zu bytes, expected %zu", db.path().c_str(), cx,
                     cy, fields[i].column, st.bytes(2 + i), TILES * es);
                return -1;
            }
            for (int r = 0; r < MAP_CHUNK; r++) {
                unsigned char *tile = base + row_offset(cx, cy, r);

                for (int x = 0; x < MAP_CHUNK; x++, tile += sizeof(struct map), v += es) {
                    memcpy(tile + fields[i].offset, v, es);
                }
            }
        }
        n++;
    }
    if (st.failed()) {
        return -1;
    }
    memcpy(copy_.data(), base, MAPSIZE);
    if (rows) {
        *rows = n;
    }
    return 1;
}

size_t MapTable::diff(std::vector<Change> &out)
{
    const unsigned char *base = map_bytes();
    size_t n = 0;

    for (int cy = 0; cy < CHUNKS_Y; cy++) {
        for (int cx = 0; cx < CHUNKS_X; cx++) {
            bool changed = false;

            for (int r = 0; r < MAP_CHUNK && !changed; r++) {
                size_t o = row_offset(cx, cy, r);

                changed = memcmp(base + o, copy_.data() + o, ROW_BYTES) != 0;
            }
            if (!changed) {
                continue;
            }
            std::vector<unsigned char> tiles = gather(base, cx, cy);

            for (int r = 0; r < MAP_CHUNK; r++) {
                memcpy(copy_.data() + row_offset(cx, cy, r), tiles.data() + r * ROW_BYTES, ROW_BYTES);
            }
            if (all_zero(tiles)) {
                tiles.clear();
            }
            out.push_back({this, (size_t)(cy * CHUNKS_X + cx), std::move(tiles)});
            n++;
        }
    }
    return n;
}
