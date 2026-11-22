/*
 * Players to and from world.db (player_db.h).
 */
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "db.h"
#include "player_db.h"
#include "record_db.h"
#include "record_fields.h"
#include <initializer_list>
#include "server.h"

namespace {


/* the player tables: every field except item[], worn[], spell[] and
   depot[] (rows in items) and item.carried (= the owner) */
std::vector<Field> without(const Field *fs, size_t n, std::initializer_list<const char *> skip)
{
	std::vector<Field> out;

	for (size_t i = 0; i<n; i++)
	{
		bool keep = true;

		for (const char *s : skip)
		{
			keep = keep && strcmp(fs[i].column, s)!=0;
		}
		if (keep)
		{
			out.push_back(fs[i]);
		}
	}
	return(out);
}

const std::vector<Field> char_vec = without(character_fields, character_field_count, { "item", "worn", "spell", "depot" });
const std::vector<Field> item_vec = without(item_record_fields, item_record_field_count, { "carried" });
const Field *const char_fields = char_vec.data();
const Field *const item_fields = item_vec.data();


/* the item arrays of a character, by place name */
struct Place
{
	const char *name;
	size_t offset;      /* of the unsigned int array in struct character */
	int count;
};

const Place places[] = {
	{ "inventory", offsetof(struct character, item), 40 },
	{ "worn", offsetof(struct character, worn), 20 },
	{ "spell", offsetof(struct character, spell), 20 },
	{ "depot", offsetof(struct character, depot), 62 },
};

unsigned int get_slot(const struct character &c, const Place &p, int pos)
{
	unsigned int v;

	memcpy(&v, (const unsigned char *)&c + p.offset + pos * sizeof(v), sizeof(v));
	return(v);
}

void set_slot(struct character &c, const Place &p, int pos, unsigned int v)
{
	memcpy((unsigned char *)&c + p.offset + pos * sizeof(v), &v, sizeof(v));
}

bool money_in_hand(unsigned int citem)
{
	return((citem & 0x80000000)!=0);
}

/* frees the items held by world.chars[cn] (as pop_load_char does) */
void free_items_of(int cn)
{
	struct character &c = world.chars[cn];

	if (c.used==USE_EMPTY)
	{
		return;
	}
	for (const Place &p : places)
	{
		for (int pos = 0; pos<p.count; pos++)
		{
			unsigned int in = get_slot(c, p, pos);

			if (in>0 && in<MAXITEM)
			{
				world.items[in].used = USE_EMPTY;
			}
		}
	}
	if (c.citem && !money_in_hand(c.citem) && c.citem<MAXITEM)
	{
		world.items[c.citem].used = USE_EMPTY;
	}
}

int free_item_slot(int hint)
{
	if (hint>0 && hint<MAXITEM && world.items[hint].used==USE_EMPTY)
	{
		return(hint);
	}
	for (int in = 1; in<MAXITEM; in++)
	{
		if (world.items[in].used==USE_EMPTY)
		{
			return(in);
		}
	}
	return(0);
}

} // namespace

bool player_db_wanted(int cn)
{
	const struct character &c = world.chars[cn];

	return(c.used!=USE_EMPTY && (c.flags & CF_PLAYER) && !(c.flags & CF_BODY));
}

bool player_db_save(Db &db, int cn)
{
	const struct character &c = world.chars[cn];
	const unsigned char *rec = (const unsigned char *)&c;
	const size_t nc = char_vec.size(), ni = item_vec.size();
	int64_t id;

	{
		Stmt st(db, ("INSERT INTO characters (slot, " + column_list(char_fields, nc) + ") VALUES (?, " +
		             placeholders(char_fields, nc) + ") ON CONFLICT(slot) DO UPDATE SET " + update_list(char_fields, nc)).c_str());

		st.bind(1, (int64_t)cn);
		bind_fields(st, 2, rec, char_fields, nc);
		if (!st.run())
		{
			return(false);
		}
	}
	{
		Stmt st(db, "SELECT id FROM characters WHERE slot=?");

		st.bind(1, (int64_t)cn);
		if (!st.step())
		{
			return(false);
		}
		id = st.int64(0);
	}
	{
		Stmt st(db, "DELETE FROM items WHERE owner=?");

		if (!st.bind(1, id).run())
		{
			return(false);
		}
	}

	Stmt ins(db, ("INSERT INTO items (owner, place, pos, slot, " + column_list(item_fields, ni) +
	              ") VALUES (?, ?, ?, ?, " + placeholders(item_fields, ni) + ")").c_str());
	auto add = [&](const char *place, int pos, unsigned int in) {
		if (in>=MAXITEM)
		{
			xlog("player_db_save: %s (%d) has item number %u in %s %d; not saved", c.name, cn, in, place, pos);
			return(true);
		}
		ins.reset();
		ins.bind(1, id).bind(2, place).bind(3, (int64_t)pos).bind(4, (int64_t)in);
		bind_fields(ins, 5, (const unsigned char *)&world.items[in], item_fields, ni);
		return(ins.run());
	};
	for (const Place &p : places)
	{
		for (int pos = 0; pos<p.count; pos++)
		{
			unsigned int in = get_slot(c, p, pos);

			if (in && !add(p.name, pos, in))
			{
				return(false);
			}
		}
	}
	if (c.citem && !money_in_hand(c.citem) && !add("hand", 0, c.citem))
	{
		return(false);
	}
	return(true);
}

bool player_db_load(Db &db, int cn)
{
	const size_t nc = char_vec.size(), ni = item_vec.size();
	struct character c = {};
	int64_t id;

	Stmt st(db, ("SELECT id, " + column_list(char_fields, nc) + " FROM characters WHERE slot=?").c_str());
	st.bind(1, (int64_t)cn);
	if (!st.step())
	{
		return(false);
	}
	id = st.int64(0);
	if (!read_fields(db, st, 1, (unsigned char *)&c, char_fields, nc))
	{
		return(false);
	}
	if (c.citem && !money_in_hand(c.citem))
	{
		c.citem = 0;    /* the hand item, if any, comes from items */
	}

	if (world.chars[cn].used!=USE_EMPTY && !(world.chars[cn].flags & CF_PLAYER))
	{
		xlog("player_db_load: slot %d held %s (not a player); replaced by %s", cn, world.chars[cn].name, c.name);
	}
	free_items_of(cn);

	Stmt is(db, ("SELECT place, pos, slot, " + column_list(item_fields, ni) +
	             " FROM items WHERE owner=? ORDER BY id").c_str());
	is.bind(1, id);
	while (is.step())
	{
		std::string place = is.text(0);
		int pos = is.integer(1), in;
		struct item x = {};
		const Place *p = nullptr;

		if (!read_fields(db, is, 3, (unsigned char *)&x, item_fields, ni))
		{
			return(false);
		}
		for (const Place &q : places)
		{
			if (place==q.name)
			{
				p = &q;
			}
		}
		if ((p && (pos<0 || pos>=p->count)) || (!p && place!="hand"))
		{
			xlog("player_db_load: %s (%d): item %s at %s %d skipped", c.name, cn, x.name, place.c_str(), pos);
			continue;
		}
		if (!(in = free_item_slot(is.integer(2))))
		{
			xlog("player_db_load: MAXITEM reached loading %s (%d)", c.name, cn);
			return(false);
		}
		x.carried = (unsigned short)cn;
		world.items[in] = x;
		if (p)
		{
			set_slot(c, *p, pos, (unsigned int)in);
		}
		else
		{
			c.citem = (unsigned int)in;
		}
	}
	if (is.failed())
	{
		return(false);
	}
	world.chars[cn] = c;
	return(true);
}

bool player_db_import(Db &db, std::string &msg)
{
	Transaction tx(db);
	int players = 0;
	char buf[120];

	if (!tx.ok() || !db.exec("DELETE FROM characters"))
	{
		msg = "cannot empty the players: " + db.error();
		return(false);
	}
	for (int cn = 1; cn<MAXCHARS; cn++)
	{
		if (player_db_wanted(cn))
		{
			if (!player_db_save(db, cn))
			{
				msg = std::string("cannot save ") + world.chars[cn].name + ": " + db.error();
				return(false);
			}
			players++;
		}
	}
	if (!tx.commit())
	{
		msg = "commit failed: " + db.error();
		return(false);
	}
	Stmt n(db, "SELECT count(*) FROM items");
	snprintf(buf, sizeof(buf), "%d players with %d items saved in %s", players, n.step() ? n.integer(0) : -1,
	         db.path().c_str());
	msg = buf;
	return(true);
}

bool player_db_export(Db &db, std::string &msg)
{
	std::vector<int> slots;
	char buf[120];

	{
		Stmt st(db, "SELECT slot FROM characters ORDER BY slot");

		while (st.step())
		{
			slots.push_back(st.integer(0));
		}
		if (st.failed())
		{
			msg = "cannot read the players: " + db.error();
			return(false);
		}
	}
	for (int cn : slots)
	{
		if (cn<=0 || cn>=MAXCHARS || !player_db_load(db, cn))
		{
			snprintf(buf, sizeof(buf), "cannot load the player in slot %d", cn);
			msg = buf;
			return(false);
		}
	}
	snprintf(buf, sizeof(buf), "%zu players loaded from %s into the world", slots.size(), db.path().c_str());
	msg = buf;
	return(true);
}
