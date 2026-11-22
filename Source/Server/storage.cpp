/*
 * The storage back-ends (storage.h).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "db.h"
#include "db_schema.h"
#include "snapshot.h"
#include "world_db.h"
#include "bans.h"
#include "server.h"
#include "config.h"
#include "storage.h"

bool DatStorage::open()
{
	return(world.open());
}

void DatStorage::sync(bool wait)
{
	world.sync(wait);
}

void DatStorage::close()
{
	world.close();
}

/* the original backup: a changed player (CF_SAVEME) with inventory, worn
   items and depot to .tmp/<cn>.chdat; merc-server load-chars reads them */
void DatStorage::save_player(int cn)
{
	pop_save_char(cn);
}

void DatStorage::describe(char *buf, size_t size) const
{
	snprintf(buf, size, "dat (the .dat files)");
}

void DatStorage::load_bans()
{
	god_read_banlist();
}

void DatStorage::save_bans()
{
	god_write_banlist();
}

struct SqliteState
{
	Db db;
	SnapshotWriter writer;
	WorldTables tables;
};

SqliteStorage::SqliteStorage() : s_(new SqliteState)
{
}

SqliteStorage::~SqliteStorage()
{
	delete s_;
}

bool SqliteStorage::open()
{
	std::string msg;

	if (!world.open())
	{
		return(false);
	}
	if (!s_->db.open(db_file(), false))
	{
		xlog("ERROR: storage sqlite: no database %s; create it with merc-server import-dat", db_file());
		world.close();
		return(false);
	}
	if (!db_migrate(s_->db, msg))
	{
		xlog("ERROR: storage sqlite: %s", msg.c_str());
		close();
		return(false);
	}
	s_->tables = world_tables();
	if (!world_db_load(s_->db, s_->tables, msg))
	{
		xlog("ERROR: storage sqlite: %s", msg.c_str());
		close();
		return(false);
	}
	xlog("Storage sqlite: %s", msg.c_str());
	interval_ = atoi(config_get("snapshot_seconds", "10")) * TICKS;
	if (interval_<TICKS)
	{
		interval_ = TICKS;
	}
	since_ = 0;
	want_ = false;
	s_->writer.start(&s_->db);
	return(true);
}

void SqliteStorage::snapshot()
{
	std::vector<Change> changes;

	for (auto &t : s_->tables)
	{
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
	if ((want_ && since_>=TICKS) || since_>=interval_)
	{
		snapshot();
	}
}

void SqliteStorage::sync(bool wait)
{
	world.sync(wait);
	if (s_->writer.running())
	{
		snapshot();
		if (wait)
		{
			s_->writer.drain();
		}
	}
}

void SqliteStorage::stats(char *buf, size_t size) const
{
	SnapshotWriter::Stats s = s_->writer.stats();

	snprintf(buf, size, "%ld snapshots, %ld changes; written: %ld (%ld records, last %.1f ms), "
	         "failed: %ld, waiting: %zu", snapshots_, changes_, s.batches, s.records, s.last_ms, s.failures, s.queued);
}

void SqliteStorage::describe(char *buf, size_t size) const
{
	char s[200];

	stats(s, sizeof(s));
	snprintf(buf, size, "sqlite (%s, a snapshot every %d s): %s", db_file(), interval_ / TICKS, s);
}

void SqliteStorage::close()
{
	if (s_->writer.running() && world.chars.is_mapped())
	{
		snapshot();
		s_->writer.stop();
		char buf[200];

		stats(buf, sizeof(buf));
		xlog("Storage sqlite: the world saved in %s (%s)", db_file(), buf);
	}
	s_->writer.stop();
	s_->tables.clear();
	s_->db.close();
	world.close();
}

static DatStorage dat_storage;
static SqliteStorage sqlite_storage;
static Storage *selected = &dat_storage;
static Storage *override_storage = nullptr;

Storage &storage()
{
	return(override_storage ? *override_storage : *selected);
}

bool storage_select(void)
{
	const char *name = config_get("storage", "dat");

	if (strcmp(name, "dat")==0)
	{
		selected = &dat_storage;
		return(true);
	}
	if (strcmp(name, "sqlite")==0)
	{
		selected = &sqlite_storage;
		return(true);
	}
	xlog("ERROR: server.conf: unknown storage \"%s\" (known: dat, sqlite)", name);
	return(false);
}

void storage_override(Storage *s)
{
	override_storage = s;
}
