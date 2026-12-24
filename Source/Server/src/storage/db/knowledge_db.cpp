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
 * What the NPCs know in world.db (knowledge_db.h).
 */
#include "storage/db/knowledge_db.h"

#include "Common/knowledge_text.h"
#include "app/game_log.h"
#include "storage/db/db.h"

namespace {

void encode(const Knowledge &knowledge, ByteWriter &out)
{
    /* none at all (a world from before them): stays none, so that every start says so */
    const auto files = knowledge == Knowledge{} ? std::map<std::string, std::string>{} : knowledge_files(knowledge, {});

    out.integer((int64_t)files.size());
    for (const auto &[name, text] : files) {
        out.text(name);
        out.text(text);
    }
}

bool write_knowledge(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM knowledge")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO knowledge (name, toml) VALUES (?, ?)");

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

int load(Knowledge &knowledge, Db &db, size_t &rows)
{
    Knowledge loaded;
    Stmt st(db, "SELECT name, toml FROM knowledge ORDER BY name");
    std::string err;

    while (st.step()) {
        TomlTable t;

        /* what is in the database was checked when it was loaded from the files */
        if (!toml_parse(st.text(1), t, err) || !read_knowledge_file(st.text(0), t, {}, loaded, err)) {
            xlog("world.db: knowledge %s: %s", st.text(0).c_str(), err.c_str());
            return -1;
        }
        rows++;
    }
    if (st.failed()) {
        return -1;
    }
    if (!rows) {
        xlog("The world has no knowledge: its NPCs answer nothing until merc-server load-content.");
        return 0;
    }
    if (!finish_knowledge(loaded, err)) {
        xlog("world.db: knowledge: %s", err.c_str());
        return -1;
    }
    knowledge = std::move(loaded);
    return 1;
}

} // namespace

EncodedTable knowledge_table(Knowledge &knowledge)
{
    return EncodedTable({.name = "knowledge",
                         .encode = [&knowledge](ByteWriter &out) { encode(knowledge, out); },
                         .write = write_knowledge,
                         .load = [&knowledge](Db &db, size_t &rows) { return load(knowledge, db, rows); }});
}
