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

	/* 2: players (P5.2): one row per player character, one per item it
	   owns. Columns = the struct fields (player_db.cpp's tables); arrays
	   as JSON arrays, strings cut at their NUL, text[] raw. slot = the
	   character / item number in the world when last saved. */
	"CREATE TABLE characters ("
	"  id   INTEGER PRIMARY KEY,"
	"  slot INTEGER NOT NULL UNIQUE,"
	"  \"used\" INTEGER NOT NULL,"
	"  \"name\" TEXT NOT NULL,"
	"  \"reference\" TEXT NOT NULL,"
	"  \"description\" TEXT NOT NULL,"
	"  \"kindred\" INTEGER NOT NULL,"
	"  \"player\" INTEGER NOT NULL,"
	"  \"pass1\" INTEGER NOT NULL,"
	"  \"pass2\" INTEGER NOT NULL,"
	"  \"sprite\" INTEGER NOT NULL,"
	"  \"sound\" INTEGER NOT NULL,"
	"  \"flags\" INTEGER NOT NULL,"
	"  \"alignment\" INTEGER NOT NULL,"
	"  \"temple_x\" INTEGER NOT NULL,"
	"  \"temple_y\" INTEGER NOT NULL,"
	"  \"tavern_x\" INTEGER NOT NULL,"
	"  \"tavern_y\" INTEGER NOT NULL,"
	"  \"temp\" INTEGER NOT NULL,"
	"  \"attrib\" TEXT NOT NULL,"
	"  \"hp\" TEXT NOT NULL,"
	"  \"endurance\" TEXT NOT NULL,"
	"  \"mana\" TEXT NOT NULL,"
	"  \"skill\" TEXT NOT NULL,"
	"  \"weapon_bonus\" INTEGER NOT NULL,"
	"  \"armor_bonus\" INTEGER NOT NULL,"
	"  \"a_hp\" INTEGER NOT NULL,"
	"  \"a_end\" INTEGER NOT NULL,"
	"  \"a_mana\" INTEGER NOT NULL,"
	"  \"light\" INTEGER NOT NULL,"
	"  \"mode\" INTEGER NOT NULL,"
	"  \"speed\" INTEGER NOT NULL,"
	"  \"points\" INTEGER NOT NULL,"
	"  \"points_tot\" INTEGER NOT NULL,"
	"  \"armor\" INTEGER NOT NULL,"
	"  \"weapon\" INTEGER NOT NULL,"
	"  \"x\" INTEGER NOT NULL,"
	"  \"y\" INTEGER NOT NULL,"
	"  \"tox\" INTEGER NOT NULL,"
	"  \"toy\" INTEGER NOT NULL,"
	"  \"frx\" INTEGER NOT NULL,"
	"  \"fry\" INTEGER NOT NULL,"
	"  \"status\" INTEGER NOT NULL,"
	"  \"status2\" INTEGER NOT NULL,"
	"  \"dir\" INTEGER NOT NULL,"
	"  \"gold\" INTEGER NOT NULL,"
	"  \"citem\" INTEGER NOT NULL,"
	"  \"creation_date\" INTEGER NOT NULL,"
	"  \"login_date\" INTEGER NOT NULL,"
	"  \"addr\" INTEGER NOT NULL,"
	"  \"current_online_time\" INTEGER NOT NULL,"
	"  \"total_online_time\" INTEGER NOT NULL,"
	"  \"comp_volume\" INTEGER NOT NULL,"
	"  \"raw_volume\" INTEGER NOT NULL,"
	"  \"idle\" INTEGER NOT NULL,"
	"  \"attack_cn\" INTEGER NOT NULL,"
	"  \"skill_nr\" INTEGER NOT NULL,"
	"  \"skill_target1\" INTEGER NOT NULL,"
	"  \"skill_target2\" INTEGER NOT NULL,"
	"  \"goto_x\" INTEGER NOT NULL,"
	"  \"goto_y\" INTEGER NOT NULL,"
	"  \"use_nr\" INTEGER NOT NULL,"
	"  \"misc_action\" INTEGER NOT NULL,"
	"  \"misc_target1\" INTEGER NOT NULL,"
	"  \"misc_target2\" INTEGER NOT NULL,"
	"  \"cerrno\" INTEGER NOT NULL,"
	"  \"escape_timer\" INTEGER NOT NULL,"
	"  \"enemy\" TEXT NOT NULL,"
	"  \"current_enemy\" INTEGER NOT NULL,"
	"  \"retry\" INTEGER NOT NULL,"
	"  \"stunned\" INTEGER NOT NULL,"
	"  \"speed_mod\" INTEGER NOT NULL,"
	"  \"last_action\" INTEGER NOT NULL,"
	"  \"unused\" INTEGER NOT NULL,"
	"  \"depot_sold\" INTEGER NOT NULL,"
	"  \"gethit_dam\" INTEGER NOT NULL,"
	"  \"gethit_bonus\" INTEGER NOT NULL,"
	"  \"light_bonus\" INTEGER NOT NULL,"
	"  \"passwd\" TEXT NOT NULL,"
	"  \"lastattack\" INTEGER NOT NULL,"
	"  \"future1\" TEXT NOT NULL,"
	"  \"sprite_override\" INTEGER NOT NULL,"
	"  \"future2\" TEXT NOT NULL,"
	"  \"depot_cost\" INTEGER NOT NULL,"
	"  \"luck\" INTEGER NOT NULL,"
	"  \"unreach\" INTEGER NOT NULL,"
	"  \"unreachx\" INTEGER NOT NULL,"
	"  \"unreachy\" INTEGER NOT NULL,"
	"  \"monster_class\" INTEGER NOT NULL,"
	"  \"future3\" TEXT NOT NULL,"
	"  \"logout_date\" INTEGER NOT NULL,"
	"  \"data\" TEXT NOT NULL,"
	"  \"text_slots\" BLOB NOT NULL,"
	"  CHECK (slot>0)"
	") STRICT;"
	"CREATE TABLE items ("
	"  id    INTEGER PRIMARY KEY,"
	"  owner INTEGER NOT NULL REFERENCES characters(id) ON DELETE CASCADE,"
	"  place TEXT NOT NULL CHECK (place IN ('inventory', 'worn', 'spell', 'depot', 'hand')),"
	"  pos   INTEGER NOT NULL,"
	"  slot  INTEGER NOT NULL,"
	"  \"used\" INTEGER NOT NULL,"
	"  \"name\" TEXT NOT NULL,"
	"  \"reference\" TEXT NOT NULL,"
	"  \"description\" TEXT NOT NULL,"
	"  \"flags\" INTEGER NOT NULL,"
	"  \"value\" INTEGER NOT NULL,"
	"  \"placement\" INTEGER NOT NULL,"
	"  \"temp\" INTEGER NOT NULL,"
	"  \"damage_state\" INTEGER NOT NULL,"
	"  \"max_age\" TEXT NOT NULL,"
	"  \"current_age\" TEXT NOT NULL,"
	"  \"max_damage\" INTEGER NOT NULL,"
	"  \"current_damage\" INTEGER NOT NULL,"
	"  \"attrib\" TEXT NOT NULL,"
	"  \"hp\" TEXT NOT NULL,"
	"  \"endurance\" TEXT NOT NULL,"
	"  \"mana\" TEXT NOT NULL,"
	"  \"skill\" TEXT NOT NULL,"
	"  \"armor\" TEXT NOT NULL,"
	"  \"weapon\" TEXT NOT NULL,"
	"  \"light\" TEXT NOT NULL,"
	"  \"duration\" INTEGER NOT NULL,"
	"  \"cost\" INTEGER NOT NULL,"
	"  \"power\" INTEGER NOT NULL,"
	"  \"active\" INTEGER NOT NULL,"
	"  \"x\" INTEGER NOT NULL,"
	"  \"y\" INTEGER NOT NULL,"
	"  \"sprite_override\" INTEGER NOT NULL,"
	"  \"sprite\" TEXT NOT NULL,"
	"  \"status\" TEXT NOT NULL,"
	"  \"gethit_dam\" TEXT NOT NULL,"
	"  \"min_rank\" INTEGER NOT NULL,"
	"  \"future\" TEXT NOT NULL,"
	"  \"future3\" TEXT NOT NULL,"
	"  \"t_bought\" INTEGER NOT NULL,"
	"  \"t_sold\" INTEGER NOT NULL,"
	"  \"driver\" INTEGER NOT NULL,"
	"  \"data\" TEXT NOT NULL,"
	"  UNIQUE (owner, place, pos)"
	") STRICT;",

	/* 3: the global counters and settings (struct global, one row; the
	   i386 padding is not stored) and the ban list (P5.3). A ban keeps its
	   position in the list: the god commands number them. */
	"CREATE TABLE globals ("
	"  id INTEGER PRIMARY KEY CHECK (id=1),"
	"  \"mdtime\" INTEGER NOT NULL,"
	"  \"mdday\" INTEGER NOT NULL,"
	"  \"mdyear\" INTEGER NOT NULL,"
	"  \"dlight\" INTEGER NOT NULL,"
	"  \"players_created\" INTEGER NOT NULL,"
	"  \"npcs_created\" INTEGER NOT NULL,"
	"  \"players_died\" INTEGER NOT NULL,"
	"  \"npcs_died\" INTEGER NOT NULL,"
	"  \"character_cnt\" INTEGER NOT NULL,"
	"  \"item_cnt\" INTEGER NOT NULL,"
	"  \"effect_cnt\" INTEGER NOT NULL,"
	"  \"expire_cnt\" INTEGER NOT NULL,"
	"  \"expire_run\" INTEGER NOT NULL,"
	"  \"gc_cnt\" INTEGER NOT NULL,"
	"  \"gc_run\" INTEGER NOT NULL,"
	"  \"lost_cnt\" INTEGER NOT NULL,"
	"  \"lost_run\" INTEGER NOT NULL,"
	"  \"reset_char\" INTEGER NOT NULL,"
	"  \"reset_item\" INTEGER NOT NULL,"
	"  \"ticker\" INTEGER NOT NULL,"
	"  \"total_online_time\" INTEGER NOT NULL,"
	"  \"online_per_hour\" TEXT NOT NULL,"
	"  \"flags\" INTEGER NOT NULL,"
	"  \"uptime\" INTEGER NOT NULL,"
	"  \"uptime_per_hour\" TEXT NOT NULL,"
	"  \"awake\" INTEGER NOT NULL,"
	"  \"body\" INTEGER NOT NULL,"
	"  \"players_online\" INTEGER NOT NULL,"
	"  \"queuesize\" INTEGER NOT NULL,"
	"  \"recv\" INTEGER NOT NULL,"
	"  \"send\" INTEGER NOT NULL,"
	"  \"transfer_reset_time\" INTEGER NOT NULL,"
	"  \"load_avg\" INTEGER NOT NULL,"
	"  \"load\" INTEGER NOT NULL,"
	"  \"max_online\" INTEGER NOT NULL,"
	"  \"max_online_per_hour\" TEXT NOT NULL,"
	"  \"fullmoon\" INTEGER NOT NULL,"
	"  \"newmoon\" INTEGER NOT NULL,"
	"  \"unique\" INTEGER NOT NULL,"
	"  \"cap\" INTEGER NOT NULL"
	") STRICT;"
	"CREATE TABLE bans ("
	"  pos     INTEGER PRIMARY KEY CHECK (pos>=0),"
	"  creator TEXT NOT NULL,"
	"  victim  TEXT NOT NULL,"
	"  addr    INTEGER NOT NULL"
	") STRICT;",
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
