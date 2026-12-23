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
 * Globals and bans in world.db (globals_db.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/globals_db.h"
#include "storage/db/record_db.h"
#include "game/session/ban_list.h"
#include "core/server.h"
#include "app/game_log.h"

namespace {

#define GL(f) offsetof(struct global, f), sizeof(((struct global *)0)->f)

/* every field of struct global (the padding is not stored); generated from data.h */
const Field global_fields[] = {
        {"mdtime", GL(mdtime), Kind::num, Elem::i32, 0},
        {"mdday", GL(mdday), Kind::num, Elem::i32, 0},
        {"mdyear", GL(mdyear), Kind::num, Elem::i32, 0},
        {"dlight", GL(dlight), Kind::num, Elem::i32, 0},
        {"character_cnt", GL(character_cnt), Kind::num, Elem::i32, 0},
        {"item_cnt", GL(item_cnt), Kind::num, Elem::i32, 0},
        {"effect_cnt", GL(effect_cnt), Kind::num, Elem::i32, 0},
        {"reset_char", GL(reset_char), Kind::num, Elem::i32, 0},
        {"reset_item", GL(reset_item), Kind::num, Elem::i32, 0},
        {"ticker", GL(ticker), Kind::num, Elem::i32, 0},
        {"total_online_time", GL(total_online_time), Kind::num, Elem::i64, 0},
        {"flags", GL(flags), Kind::num, Elem::i32, 0},
        {"uptime", GL(uptime), Kind::num, Elem::i64, 0},
        {"awake", GL(awake), Kind::num, Elem::i32, 0},
        {"players_online", GL(players_online), Kind::num, Elem::i32, 0},
        {"queuesize", GL(queuesize), Kind::num, Elem::i32, 0},
        {"recv", GL(recv), Kind::num, Elem::i64, 0},
        {"send", GL(send), Kind::num, Elem::i64, 0},
        {"load_avg", GL(load_avg), Kind::num, Elem::i32, 0},
        {"load", GL(load), Kind::num, Elem::i32, 0},
        {"max_online", GL(max_online), Kind::num, Elem::i32, 0},
        {"fullmoon", GL(fullmoon), Kind::num, Elem::i8, 0},
        {"newmoon", GL(newmoon), Kind::num, Elem::i8, 0},
        {"unique", GL(unique), Kind::num, Elem::u64, 0},
        {"cap", GL(cap), Kind::num, Elem::i32, 0},
};

#undef GL

const size_t NG = count(global_fields);

bool write_globals(Db &db, ByteReader in)
{
    struct global g;

    in.raw(&g, sizeof(g));
    Stmt st(db, ("INSERT INTO globals (id, " + column_list(global_fields, NG) + ") VALUES (1, " +
                 placeholders(global_fields, NG) + ") ON CONFLICT(id) DO UPDATE SET " + update_list(global_fields, NG))
                        .c_str());

    bind_fields(st, 1, (const unsigned char *)&g, global_fields, NG);
    return st.run();
}

/* every ban with its position; a deleted entry's place stays free */
void encode_bans(const BanList &list, ByteWriter &out)
{
    int64_t bans = 0;

    for (int n = 0; n < list.size(); n++) {
        bans += list.at(n).addr != 0;
    }
    out.integer(bans);
    for (int n = 0; n < list.size(); n++) {
        const struct ban &b = list.at(n);

        if (b.addr) {
            out.integer(n);
            out.text(std::string(b.creator, strnlen(b.creator, sizeof(b.creator))));
            out.text(std::string(b.victim, strnlen(b.victim, sizeof(b.victim))));
            out.integer(b.addr);
        }
    }
}

bool write_bans(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM bans")) {
        return false;
    }
    Stmt st(db, "INSERT INTO bans (pos, creator, victim, addr) VALUES (?, ?, ?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        const int64_t pos = in.integer();
        const std::string creator = in.text(), victim = in.text();

        st.reset();
        st.bind(1, pos).bind(2, creator).bind(3, victim).bind(4, in.integer());
        if (!st.run()) {
            return false;
        }
    }
    return true;
}

int load_globals(Db &db, size_t &rows)
{
    struct global g = *game().world.globals.data(); /* the padding stays as it is */

    Stmt st(db, ("SELECT " + column_list(global_fields, NG) + " FROM globals WHERE id=1").c_str());
    if (!st.step()) {
        return st.failed() ? -1 : 0;
    }
    if (!read_fields(db, st, 0, (unsigned char *)&g, global_fields, NG)) {
        return -1;
    }
    *game().world.globals.data() = g;
    rows = 1;
    return 1;
}

int load_bans(BanList &list, Db &db, size_t &rows)
{
    Stmt st(db, "SELECT pos, creator, victim, addr FROM bans ORDER BY pos");
    size_t n = 0;

    list.clear();
    while (st.step()) {
        int p = st.integer(0);
        std::string creator = st.text(1), victim = st.text(2);

        if (p < 0 || p >= MAXBAN) {
            xlog("bans: ban at position %d skipped (max %d)", p, MAXBAN);
            continue;
        }
        list.set(p, creator.c_str(), victim.c_str(), (unsigned int)st.int64(3));
        n++;
    }
    if (st.failed()) {
        return -1;
    }
    rows = n;
    return n ? 1 : 0;
}

} // namespace

void global_stored_bytes(const struct global &g, std::string &out)
{
    stored_bytes((const unsigned char *)&g, global_fields, NG, out);
}

EncodedTable globals_table()
{
    return EncodedTable({.name = "globals",
                         .encode = [](ByteWriter &out) { out.raw(game().world.globals.data(), sizeof(struct global)); },
                         .write = write_globals,
                         .load = load_globals});
}

EncodedTable bans_table(BanList &list)
{
    return EncodedTable({.name = "bans",
                         .encode = [&list](ByteWriter &out) { encode_bans(list, out); },
                         .write = write_bans,
                         .load = [&list](Db &db, size_t &rows) { return load_bans(list, db, rows); }});
}
