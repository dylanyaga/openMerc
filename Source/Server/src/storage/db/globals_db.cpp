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
        {"players_created", GL(players_created), Kind::num, Elem::i32, 0},
        {"npcs_created", GL(npcs_created), Kind::num, Elem::i32, 0},
        {"players_died", GL(players_died), Kind::num, Elem::i32, 0},
        {"npcs_died", GL(npcs_died), Kind::num, Elem::i32, 0},
        {"character_cnt", GL(character_cnt), Kind::num, Elem::i32, 0},
        {"item_cnt", GL(item_cnt), Kind::num, Elem::i32, 0},
        {"effect_cnt", GL(effect_cnt), Kind::num, Elem::i32, 0},
        {"expire_cnt", GL(expire_cnt), Kind::num, Elem::i32, 0},
        {"expire_run", GL(expire_run), Kind::num, Elem::i32, 0},
        {"gc_cnt", GL(gc_cnt), Kind::num, Elem::i32, 0},
        {"gc_run", GL(gc_run), Kind::num, Elem::i32, 0},
        {"lost_cnt", GL(lost_cnt), Kind::num, Elem::i32, 0},
        {"lost_run", GL(lost_run), Kind::num, Elem::i32, 0},
        {"reset_char", GL(reset_char), Kind::num, Elem::i32, 0},
        {"reset_item", GL(reset_item), Kind::num, Elem::i32, 0},
        {"ticker", GL(ticker), Kind::num, Elem::i32, 0},
        {"total_online_time", GL(total_online_time), Kind::num, Elem::i64, 0},
        {"online_per_hour", GL(online_per_hour), Kind::arr, Elem::i64, 0},
        {"flags", GL(flags), Kind::num, Elem::i32, 0},
        {"uptime", GL(uptime), Kind::num, Elem::i64, 0},
        {"uptime_per_hour", GL(uptime_per_hour), Kind::arr, Elem::i64, 0},
        {"awake", GL(awake), Kind::num, Elem::i32, 0},
        {"body", GL(body), Kind::num, Elem::i32, 0},
        {"players_online", GL(players_online), Kind::num, Elem::i32, 0},
        {"queuesize", GL(queuesize), Kind::num, Elem::i32, 0},
        {"recv", GL(recv), Kind::num, Elem::i64, 0},
        {"send", GL(send), Kind::num, Elem::i64, 0},
        {"transfer_reset_time", GL(transfer_reset_time), Kind::num, Elem::i32, 0},
        {"load_avg", GL(load_avg), Kind::num, Elem::i32, 0},
        {"load", GL(load), Kind::num, Elem::i32, 0},
        {"max_online", GL(max_online), Kind::num, Elem::i32, 0},
        {"max_online_per_hour", GL(max_online_per_hour), Kind::arr, Elem::i32, 0},
        {"fullmoon", GL(fullmoon), Kind::num, Elem::i8, 0},
        {"newmoon", GL(newmoon), Kind::num, Elem::i8, 0},
        {"unique", GL(unique), Kind::num, Elem::u64, 0},
        {"cap", GL(cap), Kind::num, Elem::i32, 0},
};

#undef GL

const size_t NG = count(global_fields);

bool write_globals(Db &db, const unsigned char *g)
{
    Stmt st(db, ("INSERT INTO globals (id, " + column_list(global_fields, NG) + ") VALUES (1, " +
                 placeholders(global_fields, NG) + ") ON CONFLICT(id) DO UPDATE SET " + update_list(global_fields, NG))
                        .c_str());

    bind_fields(st, 1, g, global_fields, NG);
    return st.run();
}

bool write_bans(Db &db, const unsigned char *bytes)
{
    int max;
    const struct ban *list = (const struct ban *)(bytes + sizeof(int));

    memcpy(&max, bytes, sizeof(int));
    if (!db.exec("DELETE FROM bans")) {
        return false;
    }
    Stmt st(db, "INSERT INTO bans (pos, creator, victim, addr) VALUES (?, ?, ?, ?)");
    for (int n = 0; n < max && n < MAXBAN; n++) {
        struct ban b;

        memcpy(&b, &list[n], sizeof(b));
        if (!b.addr) {
            continue; /* a deleted entry: its place stays free */
        }
        st.reset();
        st.bind(1, (int64_t)n)
                .bind(2, std::string(b.creator, strnlen(b.creator, sizeof(b.creator))))
                .bind(3, std::string(b.victim, strnlen(b.victim, sizeof(b.victim))))
                .bind(4, (int64_t)b.addr);
        if (!st.run()) {
            return false;
        }
    }
    return true;
}

} // namespace

void global_stored_bytes(const struct global &g, std::string &out)
{
    stored_bytes((const unsigned char *)&g, global_fields, NG, out);
}

GlobalsTable::GlobalsTable() : copy_(sizeof(struct global))
{}

bool GlobalsTable::save_all(Db &db)
{
    memcpy(copy_.data(), game().world.globals.data(), sizeof(struct global));
    return write_globals(db, copy_.data());
}

int GlobalsTable::load_all(Db &db, size_t *rows)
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
    memcpy(copy_.data(), &g, sizeof(g));
    if (rows) {
        *rows = 1;
    }
    return 1;
}

size_t GlobalsTable::diff(std::vector<Change> &out)
{
    const unsigned char *g = (const unsigned char *)game().world.globals.data();

    if (memcmp(g, copy_.data(), sizeof(struct global)) == 0) {
        return 0;
    }
    memcpy(copy_.data(), g, sizeof(struct global));
    out.push_back({this, 1, copy_});
    return 1;
}

bool GlobalsTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_globals(db, c->bytes.data())) {
            return false;
        }
    }
    return true;
}

BansTable::BansTable(BanList &list) : list_(list), copy_(list.bytes())
{}

bool BansTable::save_all(Db &db)
{
    copy_ = list_.bytes();
    return write_bans(db, copy_.data());
}

int BansTable::load_all(Db &db, size_t *rows)
{
    Stmt st(db, "SELECT pos, creator, victim, addr FROM bans ORDER BY pos");
    size_t n = 0;

    list_.clear();
    while (st.step()) {
        int p = st.integer(0);
        std::string creator = st.text(1), victim = st.text(2);

        if (p < 0 || p >= MAXBAN) {
            xlog("bans: ban at position %d skipped (max %d)", p, MAXBAN);
            continue;
        }
        list_.set(p, creator.c_str(), victim.c_str(), (unsigned int)st.int64(3));
        n++;
    }
    if (st.failed()) {
        return -1;
    }
    copy_ = list_.bytes();
    if (rows) {
        *rows = n;
    }
    return n ? 1 : 0;
}

size_t BansTable::diff(std::vector<Change> &out)
{
    std::vector<unsigned char> now = list_.bytes();

    if (now == copy_) {
        return 0;
    }
    copy_ = now;
    out.push_back({this, 0, std::move(now)});
    return 1;
}

bool BansTable::write(Db &db, const Change *begin, const Change *end) const
{
    for (const Change *c = begin; c < end; c++) {
        if (!write_bans(db, c->bytes.data())) {
            return false;
        }
    }
    return true;
}
