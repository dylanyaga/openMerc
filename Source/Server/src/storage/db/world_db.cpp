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
 * The world's tables (world_db.h).
 */
#include <memory>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/globals_db.h"
#include "storage/db/map_db.h"
#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "storage/db/recipes_db.h"
#include "storage/db/areas_db.h"
#include "storage/db/sprites_db.h"
#include "storage/db/quests_db.h"
#include "storage/db/text_files_db.h"
#include "storage/db/zones_db.h"
#include "storage/db/world_db.h"
#include "app/game.h"
#include "game/quests/quests.h"
#include "core/server.h"

static void *chars_base(void)
{
    return game().world.chars.data();
}
static void *items_base(void)
{
    return game().world.items.data();
}
static void *effects_base(void)
{
    return game().world.effects.data();
}
static void *char_templates_base(void)
{
    return game().world.char_templates.data();
}
static void *item_templates_base(void)
{
    return game().world.item_templates.data();
}

WorldTables world_tables(void)
{
    WorldTables t;

    t.push_back(std::make_unique<EncodedTable>(globals_table()));
    t.push_back(std::make_unique<EncodedTable>(bans_table(game().bans)));
    t.push_back(std::make_unique<RecordTable>("char_templates", character_fields, character_field_count,
                                              sizeof(struct character), MAXTCHARS, char_templates_base));
    t.push_back(std::make_unique<RecordTable>("item_templates", item_record_fields, item_record_field_count,
                                              sizeof(struct item), MAXTITEM, item_templates_base));
    t.push_back(std::make_unique<MapTable>());
    t.push_back(std::make_unique<RecordTable>("characters", character_fields, character_field_count,
                                              sizeof(struct character), MAXCHARS, chars_base));
    t.push_back(std::make_unique<RecordTable>("items", item_record_fields, item_record_field_count, sizeof(struct item),
                                              MAXITEM, items_base));
    t.push_back(std::make_unique<RecordTable>("effects", effect_record_fields, effect_record_field_count,
                                              sizeof(struct effect), MAXEFFECT, effects_base));
    t.push_back(std::make_unique<EncodedTable>(sprites_table(game().sprites)));
    t.push_back(std::make_unique<EncodedTable>(recipes_table(game().recipes)));
    t.push_back(std::make_unique<EncodedTable>(areas_table(game().areas)));
    t.push_back(std::make_unique<EncodedTable>(zones_table(game().zones)));
    t.push_back(std::make_unique<EncodedTable>(zone_ground_table({&game().wetness, &game().snow_cover})));
    t.push_back(std::make_unique<EncodedTable>(weather_table(game().weather)));
    t.push_back(std::make_unique<EncodedTable>(knowledge_table(game().knowledge)));
    t.push_back(std::make_unique<EncodedTable>(game_tables_table(game().tables)));
    t.push_back(std::make_unique<EncodedTable>(quests_table(game().quests->book)));
    t.push_back(std::make_unique<PlayerQuestsTable>(game().quests->log));
    return t;
}

bool world_db_load(Db &db, WorldTables &tables, std::string &msg)
{
    std::string loaded, stored;

    for (auto &t : tables) {
        size_t rows = 0;
        int r = t->load_all(db, &rows);

        if (r < 0) {
            msg = std::string("cannot load ") + t->name() + ": " + db.error();
            return false;
        }
        if (r > 0) {
            loaded += (loaded.empty() ? "" : ", ") + std::string(t->name()) + " " + std::to_string(rows);
            continue;
        }
        Transaction tx(db);

        if (!tx.ok() || !t->save_all(db) || !tx.commit()) {
            msg = std::string("cannot store ") + t->name() + ": " + db.error();
            return false;
        }
        stored += (stored.empty() ? "" : ", ") + std::string(t->name());
    }
    msg = "loaded " + (loaded.empty() ? std::string("nothing") : loaded);
    if (!stored.empty()) {
        msg += "; empty in the database, stored as they are: " + stored;
    }
    return true;
}

bool world_db_save_all(Db &db, WorldTables &tables, std::string &msg)
{
    Transaction tx(db);

    if (!tx.ok()) {
        msg = db.error();
        return false;
    }
    for (auto &t : tables) {
        if (!t->save_all(db)) {
            msg = std::string("cannot store ") + t->name() + ": " + db.error();
            return false;
        }
    }
    if (!tx.commit()) {
        msg = db.error();
        return false;
    }
    msg = "the whole world stored";
    return true;
}
