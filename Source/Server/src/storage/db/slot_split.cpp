/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "storage/db/slot_split.h"
#include "core/server.h"
#include "app/game_log.h"

namespace {

using char_layout::old_slots;
using char_layout::OldSlot;

const int TEXTS = 10, TEXT_BYTES = 160;

/* one character's old slots */
struct OldRecord {
    int data[MAXCHDATA] = {};
    std::string text[TEXTS];
    bool mapped[MAXCHDATA] = {};
};

bool parse(const std::string &json, OldRecord &r)
{
    const char *p = json.c_str();
    int i = 0;

    while (*p) {
        if (*p == '-' || (*p >= '0' && *p <= '9')) {
            char *end;
            long long v = strtoll(p, &end, 10);

            if (i >= MAXCHDATA) {
                return false;
            }
            r.data[i++] = (int)v;
            p = end;
        } else if (*p == '[' || *p == ']' || *p == ',' || *p == ' ') {
            p++;
        } else {
            return false;
        }
    }
    return true;
}

/* whether the stored slots [first, first + count) of a brain's state are all it uses */
bool in_brain(Owner brain, int first, int count)
{
    for (const OldSlot &o : old_slots) {
        if (o.owner == brain && o.kind == 'i' && first < o.first + o.count && o.first < first + count) {
            return true;
        }
    }
    return false;
}

/* a column's value as SQL text */
struct Value {
    std::string column, sql;
};

std::string number(long long v)
{
    return std::to_string(v);
}

std::string quoted(const std::string &s)
{
    std::string out = "'";

    for (char c : s) {
        out += c;
        if (c == '\'') {
            out += c;
        }
    }
    return out + "'";
}

/* the values of every field of one old record */
void split(const OldRecord &r, long long flags, std::vector<Value> &out)
{
    const int special = r.data[25];
    const bool player = (flags & CF_PLAYER) != 0, body = !player && (flags & CF_BODY) != 0, npc = !player && !body;
    const bool stunrun = npc && special == NSP_STUNRUN, city = npc && special == NSP_CITYATTACK,
               malte = npc && special == NSP_MALTE;
    auto wanted = [&](Owner o) {
        switch (o) {
        case Owner::any:
            return true;
        case Owner::player:
            return player;
        case Owner::corpse:
            return body;
        case Owner::npc:
        case Owner::npc_state:
            return npc;
        case Owner::stunrun:
            return stunrun;
        case Owner::malte:
            return malte;
        case Owner::cityattack:
            return city;
        }
        return false;
    };

    for (const OldSlot &o : old_slots) {
        if (!wanted(o.owner) || o.first == NO_OLD_SLOT) {
            continue;
        }
        const std::string col = char_layout::layout_column_name(o);
        const bool config = o.owner == Owner::npc || o.owner == Owner::npc_state;

        /* a slot a brain keeps its own state in is not the NPC's setting */
        if (config && o.kind == 'i' &&
            ((stunrun && in_brain(Owner::stunrun, o.first, o.count)) ||
             (malte && in_brain(Owner::malte, o.first, o.count)) ||
             (city && in_brain(Owner::cityattack, o.first, o.count)))) {
            continue;
        }
        if (o.kind == 's') {
            std::string t = r.text[o.first];

            /* words for the server, not a greeting */
            if (!strcmp(o.field, "say_greeting") && (t == "#stunspec" || t == "#cursespec")) {
                t = "";
            }
            out.push_back({col, quoted(t.substr(0, o.count))});
        } else if (o.kind == 't') {
            std::string a = "[";
            const std::string &t = r.text[o.first];

            for (int k = 0; k < o.count; k++) {
                int v = 0;

                if ((size_t)(k + 1) * 4 <= t.size()) {
                    memcpy(&v, t.data() + k * 4, 4);
                }
                a += (k ? "," : "") + number(v);
            }
            out.push_back({col, quoted(a + "]")});
        } else if (o.count > 1) {
            std::string a = "[";

            for (int k = 0; k < o.count; k++) {
                a += (k ? "," : "") + number(r.data[o.first + k]);
            }
            out.push_back({col, quoted(a + "]")});
        } else {
            long long v = r.data[o.first];

            if (!strcmp(o.field, "killed_by_character")) {
                v = (v & 0x10000) ? (v & 0xffff) : 0;
            } else if (!strcmp(o.field, "killed_by_template")) {
                v = (v & 0x10000) ? 0 : v;
            } else if (!strcmp(o.field, "next_stop")) {
                v = (v >= 10 && v <= 18) ? v - 10 : 0;
            }
            out.push_back({col, number(v)});
        }
    }
}

} // namespace

static bool has_column(Db &db, const std::string &table, const char *column)
{
    Stmt st(db, ("SELECT 1 FROM pragma_table_info('" + table + "') WHERE name = '" + column + "'").c_str());

    return st.step();
}

bool split_character_slots(Db &db, const char *table)
{
    const std::string t = table;
    std::vector<std::pair<std::string, std::string>> columns; /* name, type + default */

    for (const OldSlot &o : old_slots) {
        const std::string col = char_layout::layout_column_name(o);

        if (o.kind == 's') {
            columns.push_back({col, "TEXT NOT NULL DEFAULT ''"});
        } else if (o.count > 1) {
            std::string zeros = "[";

            for (int k = 0; k < o.count; k++) {
                zeros += k ? ",0" : "0";
            }
            columns.push_back({col, "TEXT NOT NULL DEFAULT '" + zeros + "]'"});
        } else {
            columns.push_back({col, "INTEGER NOT NULL DEFAULT 0"});
        }
    }
    /* a field two kinds of record share a column for: once */
    for (size_t i = 0; i < columns.size(); i++) {
        bool again = false;

        for (size_t j = 0; j < i; j++) {
            again = again || columns[j].first == columns[i].first;
        }
        if (!again && !has_column(db, t, columns[i].first.c_str()) &&
            !db.exec(("ALTER TABLE " + t + " ADD COLUMN \"" + columns[i].first + "\" " + columns[i].second).c_str())) {
            return false;
        }
    }

    if (!has_column(db, t, "data")) {
        return true; /* a world that already has the fields */
    }
    struct Row {
        long long id, flags;
        std::string data;
        std::string text;
    };
    std::vector<Row> rows;
    {
        Stmt st(db, ("SELECT id, flags, data, text_slots FROM " + t).c_str());

        while (st.step()) {
            Row r{st.int64(0), st.int64(1), st.text(2), std::string((const char *)st.blob(3), st.bytes(3))};

            rows.push_back(r);
        }
        if (st.failed()) {
            return false;
        }
    }
    long long ignored = 0;

    for (const Row &row : rows) {
        OldRecord r;

        if (!parse(row.data, r)) {
            continue; /* a world with an empty data column (tests): all zero */
        }
        for (int k = 0; k < TEXTS; k++) {
            if ((size_t)(k + 1) * TEXT_BYTES <= row.text.size()) {
                const char *p = row.text.data() + k * TEXT_BYTES;

                r.text[k] = std::string(p, strnlen(p, TEXT_BYTES));
                /* the ints of a graves list are bytes: keep them whole */
                if (k == 9) {
                    r.text[k] = std::string(p, TEXT_BYTES);
                }
            }
        }
        std::vector<Value> v;

        split(r, row.flags, v);
        std::string sql = "UPDATE " + t + " SET ";
        std::vector<std::string> seen;

        for (const Value &x : v) {
            bool dup = false;

            for (const std::string &s : seen) {
                dup = dup || s == x.column;
            }
            if (dup) {
                continue;
            }
            seen.push_back(x.column);
            sql += (seen.size() > 1 ? ", \"" : "\"") + x.column + "\"=" + x.sql;
        }
        sql += " WHERE id=" + number(row.id);
        if (!db.exec(sql.c_str())) {
            return false;
        }
    }
    (void)ignored;
    return db.exec(("ALTER TABLE " + t + " DROP COLUMN data").c_str()) &&
           db.exec(("ALTER TABLE " + t + " DROP COLUMN text_slots").c_str());
}

/* takes the columns out of the tables that have them (a world whose data[] was split by a newer server never had
   the ones that are gone since) */
static bool drop_columns(Db &db, std::initializer_list<const char *> tables,
                         std::initializer_list<const char *> columns)
{
    for (const char *table : tables) {
        for (const char *column : columns) {
            if (has_column(db, table, column) &&
                !db.exec((std::string("ALTER TABLE ") + table + " DROP COLUMN " + column).c_str())) {
                return false;
            }
        }
    }
    return true;
}

bool drop_teaching_columns(Db &db)
{
    return drop_columns(db, {"characters", "char_templates"},
                        {"npc_teach_skill", "npc_teach_exp", "npc_special_command"});
}

bool drop_unread_columns(Db &db)
{
    return drop_columns(db, {"characters", "char_templates"}, {"player_arena_fight"}) &&
           drop_columns(db, {"items", "item_templates"}, {"t_bought", "t_sold"});
}

bool add_respawn_columns(Db &db)
{
    for (const char *table : {"characters", "char_templates"}) {
        if (!has_column(db, table, "npc_respawn_minutes") &&
            !db.exec(
                    (std::string("ALTER TABLE ") + table + " ADD COLUMN npc_respawn_minutes INTEGER NOT NULL DEFAULT 0")
                            .c_str())) {
            return false;
        }
    }
    return true;
}
