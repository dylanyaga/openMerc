/*
 * Globals and bans in world.db (globals_db.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

#include "db.h"
#include "globals_db.h"
#include "record_db.h"
#include "server.h"
#include "bans.h"

namespace {

#define GL(f) offsetof(struct global, f), sizeof(((struct global *)0)->f)

/* every field of struct global except the i386 padding; generated from data.h */
const Field global_fields[] = {
	{ "mdtime", GL(mdtime), Kind::num, Elem::i32, 0 },
	{ "mdday", GL(mdday), Kind::num, Elem::i32, 0 },
	{ "mdyear", GL(mdyear), Kind::num, Elem::i32, 0 },
	{ "dlight", GL(dlight), Kind::num, Elem::i32, 0 },
	{ "players_created", GL(players_created), Kind::num, Elem::i32, 0 },
	{ "npcs_created", GL(npcs_created), Kind::num, Elem::i32, 0 },
	{ "players_died", GL(players_died), Kind::num, Elem::i32, 0 },
	{ "npcs_died", GL(npcs_died), Kind::num, Elem::i32, 0 },
	{ "character_cnt", GL(character_cnt), Kind::num, Elem::i32, 0 },
	{ "item_cnt", GL(item_cnt), Kind::num, Elem::i32, 0 },
	{ "effect_cnt", GL(effect_cnt), Kind::num, Elem::i32, 0 },
	{ "expire_cnt", GL(expire_cnt), Kind::num, Elem::i32, 0 },
	{ "expire_run", GL(expire_run), Kind::num, Elem::i32, 0 },
	{ "gc_cnt", GL(gc_cnt), Kind::num, Elem::i32, 0 },
	{ "gc_run", GL(gc_run), Kind::num, Elem::i32, 0 },
	{ "lost_cnt", GL(lost_cnt), Kind::num, Elem::i32, 0 },
	{ "lost_run", GL(lost_run), Kind::num, Elem::i32, 0 },
	{ "reset_char", GL(reset_char), Kind::num, Elem::i32, 0 },
	{ "reset_item", GL(reset_item), Kind::num, Elem::i32, 0 },
	{ "ticker", GL(ticker), Kind::num, Elem::i32, 0 },
	{ "total_online_time", GL(total_online_time), Kind::num, Elem::i64, 0 },
	{ "online_per_hour", GL(online_per_hour), Kind::arr, Elem::i64, 0 },
	{ "flags", GL(flags), Kind::num, Elem::i32, 0 },
	{ "uptime", GL(uptime), Kind::num, Elem::i64, 0 },
	{ "uptime_per_hour", GL(uptime_per_hour), Kind::arr, Elem::i64, 0 },
	{ "awake", GL(awake), Kind::num, Elem::i32, 0 },
	{ "body", GL(body), Kind::num, Elem::i32, 0 },
	{ "players_online", GL(players_online), Kind::num, Elem::i32, 0 },
	{ "queuesize", GL(queuesize), Kind::num, Elem::i32, 0 },
	{ "recv", GL(recv), Kind::num, Elem::i64, 0 },
	{ "send", GL(send), Kind::num, Elem::i64, 0 },
	{ "transfer_reset_time", GL(transfer_reset_time), Kind::num, Elem::i32, 0 },
	{ "load_avg", GL(load_avg), Kind::num, Elem::i32, 0 },
	{ "load", GL(load), Kind::num, Elem::i32, 0 },
	{ "max_online", GL(max_online), Kind::num, Elem::i32, 0 },
	{ "max_online_per_hour", GL(max_online_per_hour), Kind::arr, Elem::i32, 0 },
	{ "fullmoon", GL(fullmoon), Kind::num, Elem::i8, 0 },
	{ "newmoon", GL(newmoon), Kind::num, Elem::i8, 0 },
	{ "unique", GL(unique), Kind::num, Elem::u64, 0 },
	{ "cap", GL(cap), Kind::num, Elem::i32, 0 },
};

#undef GL

} // namespace

bool globals_db_save(Db &db)
{
	const size_t n = count(global_fields);
	std::string set;

	for (size_t i = 0; i<n; i++)
	{
		set += std::string(i ? ", \"" : "\"") + global_fields[i].column + "\"=excluded.\"" + global_fields[i].column + "\"";
	}
	Stmt st(db, ("INSERT INTO globals (id, " + column_list(global_fields, n) + ") VALUES (1, " +
	             placeholders(n) + ") ON CONFLICT(id) DO UPDATE SET " + set).c_str());
	bind_fields(st, 1, (const unsigned char *)world.globals.data(), global_fields, n);
	return(st.run());
}

bool globals_db_load(Db &db)
{
	const size_t n = count(global_fields);
	struct global g = *world.globals.data();       /* the padding stays as it is */

	Stmt st(db, ("SELECT " + column_list(global_fields, n) + " FROM globals WHERE id=1").c_str());
	if (!st.step() || !read_fields(db, st, 0, (unsigned char *)&g, global_fields, n))
	{
		return(false);
	}
	g.flags = (g.flags & ~GF_DIRTY) | (world.globals->flags & GF_DIRTY);
	*world.globals.data() = g;
	return(true);
}

bool bans_db_save(Db &db)
{
	if (!db.exec("DELETE FROM bans"))
	{
		return(false);
	}
	Stmt st(db, "INSERT INTO bans (pos, creator, victim, addr) VALUES (?, ?, ?, ?)");
	for (int n = 0; n<maxban && n<MAXBAN; n++)
	{
		if (!ban[n].addr)
		{
			continue;       /* a deleted entry: its place stays free */
		}
		st.reset();
		st.bind(1, (int64_t)n)
		.bind(2, std::string(ban[n].creator, strnlen(ban[n].creator, sizeof(ban[n].creator))))
		.bind(3, std::string(ban[n].victim, strnlen(ban[n].victim, sizeof(ban[n].victim))))
		.bind(4, (int64_t)ban[n].addr);
		if (!st.run())
		{
			return(false);
		}
	}
	return(true);
}

bool bans_db_load(Db &db)
{
	Stmt st(db, "SELECT pos, creator, victim, addr FROM bans ORDER BY pos");

	memset(ban, 0, sizeof(ban));
	maxban = 0;
	while (st.step())
	{
		int n = st.integer(0);
		std::string creator = st.text(1), victim = st.text(2);

		if (n<0 || n>=MAXBAN)
		{
			xlog("bans_db_load: ban at position %d skipped (max %d)", n, MAXBAN);
			continue;
		}
		snprintf(ban[n].creator, sizeof(ban[n].creator), "%s", creator.c_str());
		snprintf(ban[n].victim, sizeof(ban[n].victim), "%s", victim.c_str());
		ban[n].addr = (unsigned int)st.int64(3);
		if (n>=maxban)
		{
			maxban = n + 1;
		}
	}
	return(!st.failed());
}
