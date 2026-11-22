/*
 * world.db migrations (db_schema.h).
 */
#include <cstdio>

#include "db.h"
#include "db_schema.h"
#include "server.h"
#include "config.h"

/* migration n+1 is migrations[n] */
static const char *const migrations[] = {
	/* 1: the database itself */
	"CREATE TABLE meta ("
	"  key   TEXT PRIMARY KEY,"
	"  value TEXT NOT NULL"
	") STRICT;"
	"INSERT INTO meta (key, value) VALUES ('created', strftime('%Y-%m-%dT%H:%M:%SZ', 'now'));",
};

int db_schema_version(void)
{
	return((int)(sizeof(migrations) / sizeof(migrations[0])));
}

bool db_migrate(Db &db, std::string &msg)
{
	int have = db.user_version(), want = db_schema_version();
	char buf[160];

	if (have<0)
	{
		msg = "cannot read the schema version: " + db.error();
		return(false);
	}
	if (have>want)
	{
		snprintf(buf, sizeof(buf), "%s is at schema version %d; this merc-server knows only up to %d",
		         db.path().c_str(), have, want);
		msg = buf;
		return(false);
	}
	for (int v = have; v<want; v++)
	{
		Transaction tx(db);

		if (!tx.ok() || !db.exec(migrations[v]) || !db.set_user_version(v + 1) || !tx.commit())
		{
			snprintf(buf, sizeof(buf), "migration %d failed: ", v + 1);
			msg = buf + db.error();
			return(false);
		}
		xlog("Database %s: migrated to schema version %d", db.path().c_str(), v + 1);
	}
	if (have==want)
	{
		snprintf(buf, sizeof(buf), "%s is at schema version %d (up to date)", db.path().c_str(), want);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%s migrated from schema version %d to %d", db.path().c_str(), have, want);
	}
	msg = buf;
	return(true);
}

const char *db_file(void)
{
	return(config_get("db_file", "world.db"));
}
