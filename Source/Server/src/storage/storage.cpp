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
 * The storage back-ends (storage.h).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/snapshot.h"
#include "storage/db/world_db.h"
#include "core/server.h"
#include "app/app.h"
#include "storage/storage.h"
#include "app/game_log.h"

struct SqliteState {
    Db db;
    SnapshotWriter writer;
    WorldTables tables;
};

SqliteStorage::SqliteStorage() : s_(new SqliteState)
{}

SqliteStorage::~SqliteStorage()
{
    delete s_;
}

bool SqliteStorage::open()
{
    std::string msg;
    struct stat st;

    if (stat(db_file(), &st)) {
        xlog("ERROR: no world here: %s does not exist (merc-server init <dir> makes a new world, "
             "merc-server import-dat brings in an old one's .dat files)",
             db_file());
        return false;
    }
    if (!game().world.create()) {
        return false;
    }
    if (!s_->db.open(db_file(), false)) {
        xlog("ERROR: storage: cannot open %s: %s", db_file(), s_->db.error().c_str());
        game().world.close();
        return false;
    }
    if (!db_migrate(s_->db, msg)) {
        xlog("ERROR: storage: %s", msg.c_str());
        close();
        return false;
    }
    s_->tables = world_tables();
    if (!world_db_load(s_->db, s_->tables, msg)) {
        xlog("ERROR: storage: %s", msg.c_str());
        close();
        return false;
    }
    xlog("Storage sqlite: %s", msg.c_str());
    interval_ = app().config.get_int("snapshot_seconds", 10) * TICKS;
    if (interval_ < TICKS) {
        interval_ = TICKS;
    }
    since_ = 0;
    want_ = false;
    s_->writer.start(&s_->db);
    return true;
}

void SqliteStorage::snapshot()
{
    std::vector<Change> changes;

    for (auto &t : s_->tables) {
        t->diff(changes);
    }
    since_ = 0;
    want_ = false;
    snapshots_++;
    changes_ += (long)changes.size();
    s_->writer.submit(std::move(changes));
}

void SqliteStorage::tick()
{
    since_++;
    if ((want_ && since_ >= TICKS) || since_ >= interval_) {
        snapshot();
    }
}

void SqliteStorage::sync(bool wait)
{
    if (s_->writer.running()) {
        snapshot();
        if (wait) {
            s_->writer.drain();
        }
    }
}

void SqliteStorage::stats(char *buf, size_t size) const
{
    SnapshotWriter::Stats s = s_->writer.stats();

    snprintf(buf, size,
             "%ld snapshots, %ld changes; written: %ld (%ld records, last %.1f ms), "
             "failed: %ld, waiting: %zu",
             snapshots_, changes_, s.batches, s.records, s.last_ms, s.failures, s.queued);
}

void SqliteStorage::describe(char *buf, size_t size) const
{
    char s[200];

    stats(s, sizeof(s));
    snprintf(buf, size, "sqlite (%s, a snapshot every %d s): %s", db_file(), interval_ / TICKS, s);
}

void SqliteStorage::close()
{
    if (s_->writer.running() && game().world.is_open()) {
        snapshot();
        s_->writer.stop();
        char buf[200];

        stats(buf, sizeof(buf));
        xlog("Storage sqlite: the world saved in %s (%s)", db_file(), buf);
    }
    s_->writer.stop();
    s_->tables.clear();
    s_->db.close();
    game().world.close();
}

static SqliteStorage sqlite_storage;
static Storage *override_storage = nullptr;

Storage &storage()
{
    return override_storage ? *override_storage : sqlite_storage;
}

bool storage_select(void)
{
    const char *name = app().config.get("storage", "sqlite");

    if (strcmp(name, "sqlite") == 0) {
        return true;
    }
    if (strcmp(name, "dat") == 0) {
        xlog("ERROR: server.conf: storage = dat is gone: the world lives in world.db now. Bring the .dat "
             "files in once with merc-server import-dat, then remove the storage line");
        return false;
    }
    xlog("ERROR: server.conf: unknown storage \"%s\" (only sqlite)", name);
    return false;
}

void storage_override(Storage *s)
{
    override_storage = s;
}
