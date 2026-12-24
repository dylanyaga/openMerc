/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "storage/db/text_files_db.h"

#include <map>

#include "Common/game_tables.h"
#include "Common/knowledge_text.h"
#include "app/game_log.h"
#include "storage/db/db.h"

namespace {

using Files = std::map<std::string, std::string>; /* the text by the name */

bool write_files(Db &db, ByteReader in, const std::string &table)
{
    if (!db.exec(("DELETE FROM " + table).c_str())) {
        return false;
    }
    Stmt ins(db, ("INSERT INTO " + table + " (name, toml) VALUES (?, ?)").c_str());

    for (int64_t n = in.integer(); n > 0; n--) {
        const std::string name = in.text();

        ins.reset();
        ins.bind(1, name).bind(2, in.text());
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

/* `value` as table `table`. files(value): its files. read(name, toml, value, err) takes one, finish(value, err) looks at
   the whole; `none` is said at every start of a world that has none yet */
template <class T, class FilesOf, class Read, class Finish>
EncodedTable text_files_table(const char *table, const char *none, T &value, FilesOf files, Read read, Finish finish)
{
    const auto encode = [&value, files](ByteWriter &out) {
        /* none at all (a world from before them): stays none, so that every start says so */
        const Files all = value == T{} ? Files{} : files(value);

        out.integer((int64_t)all.size());
        for (const auto &[name, text] : all) {
            out.text(name);
            out.text(text);
        }
    };
    const auto load = [&value, table, none, read, finish](Db &db, size_t &rows) {
        T loaded;
        Stmt st(db, (std::string("SELECT name, toml FROM ") + table + " ORDER BY name").c_str());
        std::string err;

        while (st.step()) {
            TomlTable t;

            /* what is in the database was checked when it was loaded from the files */
            if (!toml_parse(st.text(1), t, err) || !read(st.text(0), t, loaded, err)) {
                xlog("world.db: %s %s: %s", table, st.text(0).c_str(), err.c_str());
                return -1;
            }
            rows++;
        }
        if (st.failed()) {
            return -1;
        }
        if (!rows) {
            xlog("%s until merc-server load-content.", none);
            return 0;
        }
        if (!finish(loaded, err)) {
            xlog("world.db: %s: %s", table, err.c_str());
            return -1;
        }
        value = std::move(loaded);
        return 1;
    };

    return EncodedTable({.name = table,
                         .encode = encode,
                         .write = [table](Db &db, ByteReader in) { return write_files(db, in, table); },
                         .load = load});
}

} // namespace

EncodedTable knowledge_table(Knowledge &knowledge)
{
    return text_files_table(
            "knowledge", "The world has no knowledge: its NPCs answer nothing", knowledge,
            [](const Knowledge &k) { return knowledge_files(k, {}); },
            [](const std::string &name, const TomlTable &t, Knowledge &k, std::string &err) {
                return read_knowledge_file(name, t, {}, k, err);
            },
            finish_knowledge);
}

EncodedTable game_tables_table(GameTables &tables)
{
    return text_files_table(
            "game_tables",
            "The world has no tables: its creatures and stone piles hold nothing and the Labyrinth is closed", tables,
            [](const GameTables &t) { return table_files(t, {}); },
            [](const std::string &name, const TomlTable &t, GameTables &all, std::string &err) {
                return read_table_file(name, t, {}, all, err);
            },
            [](GameTables &, std::string &) { return true; });
}
