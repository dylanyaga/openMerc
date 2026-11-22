/*
 * The storage back-ends (storage.h).
 */
#include <cstring>
#include <string>

#include "db.h"
#include "db_schema.h"
#include "player_db.h"
#include "globals_db.h"
#include "template_db.h"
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

void DatStorage::load_bans()
{
	god_read_banlist();
}

void DatStorage::save_bans()
{
	god_write_banlist();
}

SqliteStorage::SqliteStorage() : db_(new Db)
{
}

SqliteStorage::~SqliteStorage()
{
	delete db_;
}

bool SqliteStorage::open()
{
	std::string msg;

	if (!world.open())
	{
		return(false);
	}
	if (!db_->open(db_file(), false))
	{
		xlog("ERROR: storage sqlite: no database %s; create it with merc-server import-dat", db_file());
		world.close();
		return(false);
	}
	if (!db_migrate(*db_, msg))
	{
		xlog("ERROR: storage sqlite: %s", msg.c_str());
		close();
		return(false);
	}
	{
		Stmt st(*db_, "SELECT count(*) FROM characters");

		if (!st.step() || st.integer(0)==0)
		{
			xlog("ERROR: storage sqlite: %s holds no players; copy them from .dat with merc-server import-dat",
			     db_file());
			close();
			return(false);
		}
	}
	if (!player_db_export(*db_, msg))
	{
		xlog("ERROR: storage sqlite: %s", msg.c_str());
		close();
		return(false);
	}
	xlog("Storage sqlite: %s", msg.c_str());
	if (globals_db_load(*db_))
	{
		xlog("Storage sqlite: globals (ticker %d) loaded", world.globals->ticker);
	}
	else
	{
		xlog("Storage sqlite: no globals in %s yet; keeping global.dat's (saved from now on)", db_file());
	}
	{
		size_t rows = 0;

		if (templates_db_load_all(*db_, &rows))
		{
			xlog("Storage sqlite: %zu templates loaded", rows);
		}
		else
		{
			Transaction tx(*db_);

			if (!tx.ok() || !templates_db_save_all(*db_) || !tx.commit())
			{
				xlog("ERROR: storage sqlite: could not store the templates: %s", db_->error().c_str());
				close();
				return(false);
			}
			xlog("Storage sqlite: no templates in %s yet; stored those of tchar.dat/titem.dat", db_file());
		}
	}
	return(true);
}

void SqliteStorage::sync(bool wait)
{
	world.sync(wait);
	if (db_->is_open())
	{
		Transaction tx(*db_);
		size_t changed = 0;

		if (tx.ok() && globals_db_save(*db_) && templates_db_save_changed(*db_, &changed) && tx.commit())
		{
			templates_db_committed();
			if (changed)
			{
				xlog("Storage sqlite: %zu changed templates saved", changed);
			}
		}
		else
		{
			templates_db_rolled_back();
			failures_++;
			xlog("ERROR: storage sqlite: could not save the globals and templates: %s", db_->error().c_str());
		}
	}
	if (wait && db_->is_open())
	{
		db_->exec("PRAGMA wal_checkpoint(PASSIVE)");
	}
}

void SqliteStorage::close()
{
	if (db_->is_open() && world.chars.is_mapped())
	{
		Transaction tx(*db_);
		int n = 0;

		for (int cn = 1; cn<MAXCHARS && tx.ok(); cn++)
		{
			if (player_db_wanted(cn))
			{
				if (!player_db_save(*db_, cn))
				{
					break;
				}
				n++;
			}
		}
		size_t changed = 0;

		if (tx.ok() && globals_db_save(*db_) && templates_db_save_changed(*db_, &changed) && tx.commit())
		{
			templates_db_committed();
			xlog("Storage sqlite: %d players, the globals and %zu changed templates saved in %s", n, changed, db_file());
		}
		else
		{
			templates_db_rolled_back();
			xlog("ERROR: storage sqlite: saving the players at shutdown failed: %s", db_->error().c_str());
		}
	}
	db_->close();
	world.close();
}

bool SqliteStorage::save(int cn, int co, const char *why)
{
	Transaction tx(*db_);
	bool ok = tx.ok();

	if (cn>0 && cn<MAXCHARS && player_db_wanted(cn))
	{
		ok = ok && player_db_save(*db_, cn);
	}
	if (co!=cn && co>0 && co<MAXCHARS && player_db_wanted(co))
	{
		ok = ok && player_db_save(*db_, co);
	}
	ok = ok && tx.commit();
	if (ok)
	{
		saves_++;
	}
	else
	{
		failures_++;
		xlog("ERROR: storage sqlite: could not save %d/%d (%s): %s", cn, co, why, db_->error().c_str());
	}
	return(ok);
}

void SqliteStorage::player_login(int cn)
{
	save(cn, cn, "login");
}

void SqliteStorage::player_logout(int cn)
{
	save(cn, cn, "logout");
}

/* the next online player after the last one saved, whatever cn the clock
   offers (DatStorage's rolling save only ever reaches every 32nd slot) */
void SqliteStorage::save_player(int)
{
	for (int i = 0; i<MAXCHARS; i++)
	{
		cursor_ = cursor_ % (MAXCHARS - 1) + 1;
		if (world.chars[cursor_].used==USE_ACTIVE && player_db_wanted(cursor_))
		{
			save(cursor_, cursor_, "rolling");
			return;
		}
	}
}

void SqliteStorage::transfer(int cn, int co)
{
	save(cn, co, "transfer");
}

void SqliteStorage::load_bans()
{
	if (!bans_db_load(*db_))
	{
		xlog("ERROR: storage sqlite: could not read the ban list: %s", db_->error().c_str());
	}
}

void SqliteStorage::save_bans()
{
	Transaction tx(*db_);

	if (!tx.ok() || !bans_db_save(*db_) || !tx.commit())
	{
		failures_++;
		xlog("ERROR: storage sqlite: could not save the ban list: %s", db_->error().c_str());
	}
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
