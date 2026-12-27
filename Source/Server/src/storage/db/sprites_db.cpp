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
 * The sprites' numbers and names in world.db (sprites_db.h).
 */
#include "storage/db/sprites_db.h"

#include <cstdint>
#include <string>

#include "app/game_log.h"
#include "game/world/sprite_table.h"
#include "storage/db/db.h"

namespace {

void encode(const SpriteTable &sprites, ByteWriter &out)
{
    out.integer((int64_t)sprites.names().size());
    for (const auto &[number, name] : sprites.names()) {
        out.integer(number);
        out.text(name);
    }
}

bool write_sprites(Db &db, ByteReader in)
{
    if (!db.exec("DELETE FROM sprites")) {
        return false;
    }
    Stmt ins(db, "INSERT INTO sprites (id, name) VALUES (?, ?)");

    for (int64_t n = in.integer(); n > 0; n--) {
        const int64_t number = in.integer();

        ins.reset();
        ins.bind(1, number).bind(2, in.text());
        if (!ins.run()) {
            return false;
        }
    }
    return true;
}

int load(SpriteTable &sprites, Db &db, size_t &rows)
{
    SpriteTable loaded;
    Stmt st(db, "SELECT id, name FROM sprites ORDER BY id");

    while (st.step()) {
        loaded.add((int)st.integer(0), st.text(1));
    }
    if (st.failed()) {
        return -1;
    }
    rows = loaded.names().size();
    if (!rows) {
        xlog("The world knows no sprites: nothing in it changes its looks with wear until merc-server load-content.");
        return 0;
    }
    sprites = std::move(loaded);
    return 1;
}

} // namespace

EncodedTable sprites_table(SpriteTable &sprites)
{
    return EncodedTable({.name = "sprites",
                         .encode = [&sprites](ByteWriter &out) { encode(sprites, out); },
                         .write = write_sprites,
                         .load = [&sprites](Db &db, size_t &rows) { return load(sprites, db, rows); }});
}
