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
#include "server.h"

namespace {

enum class Kind { num, arr, str, raw };
enum class Elem { u8, i8, u16, i16, u32, i32, u64 };

/* one record field = one column. row_bytes: for a two-dimensional array,
   the size of one row (it is stored as a JSON array of rows); else 0 */
struct Field
{
	const char *column;
	size_t offset, size;
	Kind kind;
	Elem elem;
	size_t row_bytes;
};

#define CH(f) offsetof(struct character, f), sizeof(((struct character *)0)->f)
#define IT(f) offsetof(struct item, f), sizeof(((struct item *)0)->f)

/* every field of struct character except item[], worn[], spell[] and
   depot[] (rows in items), in record order; generated from data.h */
const Field char_fields[] = {
	{ "used", CH(used), Kind::num, Elem::u8, 0 },
	{ "name", CH(name), Kind::str, Elem::i8, 0 },
	{ "reference", CH(reference), Kind::str, Elem::i8, 0 },
	{ "description", CH(description), Kind::str, Elem::i8, 0 },
	{ "kindred", CH(kindred), Kind::num, Elem::i32, 0 },
	{ "player", CH(player), Kind::num, Elem::i32, 0 },
	{ "pass1", CH(pass1), Kind::num, Elem::u32, 0 },
	{ "pass2", CH(pass2), Kind::num, Elem::u32, 0 },
	{ "sprite", CH(sprite), Kind::num, Elem::u16, 0 },
	{ "sound", CH(sound), Kind::num, Elem::u16, 0 },
	{ "flags", CH(flags), Kind::num, Elem::u64, 0 },
	{ "alignment", CH(alignment), Kind::num, Elem::i16, 0 },
	{ "temple_x", CH(temple_x), Kind::num, Elem::u16, 0 },
	{ "temple_y", CH(temple_y), Kind::num, Elem::u16, 0 },
	{ "tavern_x", CH(tavern_x), Kind::num, Elem::u16, 0 },
	{ "tavern_y", CH(tavern_y), Kind::num, Elem::u16, 0 },
	{ "temp", CH(temp), Kind::num, Elem::u16, 0 },
	{ "attrib", CH(attrib), Kind::arr, Elem::u8, sizeof(((struct character *)0)->attrib[0]) },
	{ "hp", CH(hp), Kind::arr, Elem::u16, 0 },
	{ "endurance", CH(end), Kind::arr, Elem::u16, 0 },
	{ "mana", CH(mana), Kind::arr, Elem::u16, 0 },
	{ "skill", CH(skill), Kind::arr, Elem::u8, sizeof(((struct character *)0)->skill[0]) },
	{ "weapon_bonus", CH(weapon_bonus), Kind::num, Elem::u8, 0 },
	{ "armor_bonus", CH(armor_bonus), Kind::num, Elem::u8, 0 },
	{ "a_hp", CH(a_hp), Kind::num, Elem::i32, 0 },
	{ "a_end", CH(a_end), Kind::num, Elem::i32, 0 },
	{ "a_mana", CH(a_mana), Kind::num, Elem::i32, 0 },
	{ "light", CH(light), Kind::num, Elem::u8, 0 },
	{ "mode", CH(mode), Kind::num, Elem::u8, 0 },
	{ "speed", CH(speed), Kind::num, Elem::i16, 0 },
	{ "points", CH(points), Kind::num, Elem::i32, 0 },
	{ "points_tot", CH(points_tot), Kind::num, Elem::i32, 0 },
	{ "armor", CH(armor), Kind::num, Elem::i16, 0 },
	{ "weapon", CH(weapon), Kind::num, Elem::i16, 0 },
	{ "x", CH(x), Kind::num, Elem::i16, 0 },
	{ "y", CH(y), Kind::num, Elem::i16, 0 },
	{ "tox", CH(tox), Kind::num, Elem::i16, 0 },
	{ "toy", CH(toy), Kind::num, Elem::i16, 0 },
	{ "frx", CH(frx), Kind::num, Elem::i16, 0 },
	{ "fry", CH(fry), Kind::num, Elem::i16, 0 },
	{ "status", CH(status), Kind::num, Elem::i16, 0 },
	{ "status2", CH(status2), Kind::num, Elem::i16, 0 },
	{ "dir", CH(dir), Kind::num, Elem::u8, 0 },
	{ "gold", CH(gold), Kind::num, Elem::i32, 0 },
	{ "citem", CH(citem), Kind::num, Elem::u32, 0 },
	{ "creation_date", CH(creation_date), Kind::num, Elem::i32, 0 },
	{ "login_date", CH(login_date), Kind::num, Elem::i32, 0 },
	{ "addr", CH(addr), Kind::num, Elem::u32, 0 },
	{ "current_online_time", CH(current_online_time), Kind::num, Elem::u32, 0 },
	{ "total_online_time", CH(total_online_time), Kind::num, Elem::u32, 0 },
	{ "comp_volume", CH(comp_volume), Kind::num, Elem::u32, 0 },
	{ "raw_volume", CH(raw_volume), Kind::num, Elem::u32, 0 },
	{ "idle", CH(idle), Kind::num, Elem::u32, 0 },
	{ "attack_cn", CH(attack_cn), Kind::num, Elem::u16, 0 },
	{ "skill_nr", CH(skill_nr), Kind::num, Elem::u16, 0 },
	{ "skill_target1", CH(skill_target1), Kind::num, Elem::u16, 0 },
	{ "skill_target2", CH(skill_target2), Kind::num, Elem::u16, 0 },
	{ "goto_x", CH(goto_x), Kind::num, Elem::u16, 0 },
	{ "goto_y", CH(goto_y), Kind::num, Elem::u16, 0 },
	{ "use_nr", CH(use_nr), Kind::num, Elem::u16, 0 },
	{ "misc_action", CH(misc_action), Kind::num, Elem::u16, 0 },
	{ "misc_target1", CH(misc_target1), Kind::num, Elem::u16, 0 },
	{ "misc_target2", CH(misc_target2), Kind::num, Elem::u16, 0 },
	{ "cerrno", CH(cerrno), Kind::num, Elem::u16, 0 },
	{ "escape_timer", CH(escape_timer), Kind::num, Elem::u16, 0 },
	{ "enemy", CH(enemy), Kind::arr, Elem::u16, 0 },
	{ "current_enemy", CH(current_enemy), Kind::num, Elem::u16, 0 },
	{ "retry", CH(retry), Kind::num, Elem::u16, 0 },
	{ "stunned", CH(stunned), Kind::num, Elem::u16, 0 },
	{ "speed_mod", CH(speed_mod), Kind::num, Elem::i8, 0 },
	{ "last_action", CH(last_action), Kind::num, Elem::i8, 0 },
	{ "unused", CH(unused), Kind::num, Elem::i8, 0 },
	{ "depot_sold", CH(depot_sold), Kind::num, Elem::i8, 0 },
	{ "gethit_dam", CH(gethit_dam), Kind::num, Elem::i8, 0 },
	{ "gethit_bonus", CH(gethit_bonus), Kind::num, Elem::i8, 0 },
	{ "light_bonus", CH(light_bonus), Kind::num, Elem::u8, 0 },
	{ "passwd", CH(passwd), Kind::str, Elem::i8, 0 },
	{ "lastattack", CH(lastattack), Kind::num, Elem::i8, 0 },
	{ "future1", CH(future1), Kind::arr, Elem::i8, 0 },
	{ "sprite_override", CH(sprite_override), Kind::num, Elem::i16, 0 },
	{ "future2", CH(future2), Kind::arr, Elem::i16, 0 },
	{ "depot_cost", CH(depot_cost), Kind::num, Elem::i32, 0 },
	{ "luck", CH(luck), Kind::num, Elem::i32, 0 },
	{ "unreach", CH(unreach), Kind::num, Elem::i32, 0 },
	{ "unreachx", CH(unreachx), Kind::num, Elem::i32, 0 },
	{ "unreachy", CH(unreachy), Kind::num, Elem::i32, 0 },
	{ "monster_class", CH(monster_class), Kind::num, Elem::i32, 0 },
	{ "future3", CH(future3), Kind::arr, Elem::i32, 0 },
	{ "logout_date", CH(logout_date), Kind::num, Elem::i32, 0 },
	{ "data", CH(data), Kind::arr, Elem::i32, 0 },
	{ "text_slots", CH(text), Kind::raw, Elem::i8, 0 },
};

/* every field of struct item except carried (= the owner), in record order */
const Field item_fields[] = {
	{ "used", IT(used), Kind::num, Elem::u8, 0 },
	{ "name", IT(name), Kind::str, Elem::i8, 0 },
	{ "reference", IT(reference), Kind::str, Elem::i8, 0 },
	{ "description", IT(description), Kind::str, Elem::i8, 0 },
	{ "flags", IT(flags), Kind::num, Elem::u64, 0 },
	{ "value", IT(value), Kind::num, Elem::u32, 0 },
	{ "placement", IT(placement), Kind::num, Elem::u16, 0 },
	{ "temp", IT(temp), Kind::num, Elem::u16, 0 },
	{ "damage_state", IT(damage_state), Kind::num, Elem::u8, 0 },
	{ "max_age", IT(max_age), Kind::arr, Elem::u32, 0 },
	{ "current_age", IT(current_age), Kind::arr, Elem::u32, 0 },
	{ "max_damage", IT(max_damage), Kind::num, Elem::u32, 0 },
	{ "current_damage", IT(current_damage), Kind::num, Elem::u32, 0 },
	{ "attrib", IT(attrib), Kind::arr, Elem::i8, sizeof(((struct item *)0)->attrib[0]) },
	{ "hp", IT(hp), Kind::arr, Elem::i16, 0 },
	{ "endurance", IT(end), Kind::arr, Elem::i16, 0 },
	{ "mana", IT(mana), Kind::arr, Elem::i16, 0 },
	{ "skill", IT(skill), Kind::arr, Elem::i8, sizeof(((struct item *)0)->skill[0]) },
	{ "armor", IT(armor), Kind::arr, Elem::i8, 0 },
	{ "weapon", IT(weapon), Kind::arr, Elem::i8, 0 },
	{ "light", IT(light), Kind::arr, Elem::i16, 0 },
	{ "duration", IT(duration), Kind::num, Elem::u32, 0 },
	{ "cost", IT(cost), Kind::num, Elem::u32, 0 },
	{ "power", IT(power), Kind::num, Elem::u32, 0 },
	{ "active", IT(active), Kind::num, Elem::u32, 0 },
	{ "x", IT(x), Kind::num, Elem::u16, 0 },
	{ "y", IT(y), Kind::num, Elem::u16, 0 },
	{ "sprite_override", IT(sprite_override), Kind::num, Elem::u16, 0 },
	{ "sprite", IT(sprite), Kind::arr, Elem::i16, 0 },
	{ "status", IT(status), Kind::arr, Elem::u8, 0 },
	{ "gethit_dam", IT(gethit_dam), Kind::arr, Elem::i8, 0 },
	{ "min_rank", IT(min_rank), Kind::num, Elem::i8, 0 },
	{ "future", IT(future), Kind::arr, Elem::i8, 0 },
	{ "future3", IT(future3), Kind::arr, Elem::i32, 0 },
	{ "t_bought", IT(t_bought), Kind::num, Elem::i32, 0 },
	{ "t_sold", IT(t_sold), Kind::num, Elem::i32, 0 },
	{ "driver", IT(driver), Kind::num, Elem::u8, 0 },
	{ "data", IT(data), Kind::arr, Elem::u32, 0 },
};

#undef CH
#undef IT

template<size_t N>
constexpr size_t count(const Field (&)[N])
{
	return(N);
}

size_t elem_size(Elem e)
{
	switch (e)
	{
	case Elem::u8: case Elem::i8:   return(1);
	case Elem::u16: case Elem::i16: return(2);
	case Elem::u32: case Elem::i32: return(4);
	case Elem::u64:                 return(8);
	}
	return(1);
}

int64_t get_elem(const unsigned char *p, Elem e)
{
	switch (e)
	{
	case Elem::u8:  { uint8_t v;  memcpy(&v, p, 1); return(v); }
	case Elem::i8:  { int8_t v;   memcpy(&v, p, 1); return(v); }
	case Elem::u16: { uint16_t v; memcpy(&v, p, 2); return(v); }
	case Elem::i16: { int16_t v;  memcpy(&v, p, 2); return(v); }
	case Elem::u32: { uint32_t v; memcpy(&v, p, 4); return(v); }
	case Elem::i32: { int32_t v;  memcpy(&v, p, 4); return(v); }
	case Elem::u64: { uint64_t v; memcpy(&v, p, 8); return((int64_t)v); }  /* the bit pattern */
	}
	return(0);
}

void put_elem(unsigned char *p, Elem e, int64_t value)
{
	switch (e)
	{
	case Elem::u8:  { uint8_t v = (uint8_t)value;   memcpy(p, &v, 1); break; }
	case Elem::i8:  { int8_t v = (int8_t)value;     memcpy(p, &v, 1); break; }
	case Elem::u16: { uint16_t v = (uint16_t)value; memcpy(p, &v, 2); break; }
	case Elem::i16: { int16_t v = (int16_t)value;   memcpy(p, &v, 2); break; }
	case Elem::u32: { uint32_t v = (uint32_t)value; memcpy(p, &v, 4); break; }
	case Elem::i32: { int32_t v = (int32_t)value;   memcpy(p, &v, 4); break; }
	case Elem::u64: { uint64_t v = (uint64_t)value; memcpy(p, &v, 8); break; }
	}
}

/* [1,2,3], or [[1,2],[3,4]] for a two-dimensional array */
std::string encode_array(const unsigned char *rec, const Field &f)
{
	size_t es = elem_size(f.elem), n = f.size / es, per = f.row_bytes ? f.row_bytes / es : n;
	std::string out = "[";
	char buf[24];

	for (size_t i = 0; i<n; i++)
	{
		if (per<n && i % per==0)
		{
			out += i ? ",[" : "[";
		}
		else if (i)
		{
			out += ",";
		}
		snprintf(buf, sizeof(buf), "%lld", (long long)get_elem(rec + f.offset + i * es, f.elem));
		out += buf;
		if (per<n && (i + 1) % per==0)
		{
			out += "]";
		}
	}
	return(out + "]");
}

/* the numbers of a JSON array (nesting ignored), exactly as many as the
   field has elements */
bool decode_array(const std::string &s, unsigned char *rec, const Field &f)
{
	size_t es = elem_size(f.elem), n = f.size / es, i = 0;
	const char *p = s.c_str();

	while (*p)
	{
		if (*p=='-' || (*p>='0' && *p<='9'))
		{
			char *end;
			long long v = strtoll(p, &end, 10);

			if (i>=n)
			{
				return(false);
			}
			put_elem(rec + f.offset + i * es, f.elem, v);
			i++;
			p = end;
		}
		else if (*p=='[' || *p==']' || *p==',' || *p==' ')
		{
			p++;
		}
		else
		{
			return(false);
		}
	}
	return(i==n);
}

std::string column_list(const Field *fs, size_t n)
{
	std::string out;

	for (size_t i = 0; i<n; i++)
	{
		out += (i ? ", \"" : "\"") + std::string(fs[i].column) + "\"";
	}
	return(out);
}

std::string placeholders(size_t n)
{
	std::string out;

	for (size_t i = 0; i<n; i++)
	{
		out += i ? ", ?" : "?";
	}
	return(out);
}

/* binds the fields of <rec> to parameters first, first+1, ... */
void bind_fields(Stmt &st, int first, const unsigned char *rec, const Field *fs, size_t n)
{
	for (size_t i = 0; i<n; i++)
	{
		const Field &f = fs[i];
		int k = first + (int)i;

		switch (f.kind)
		{
		case Kind::num: st.bind(k, get_elem(rec + f.offset, f.elem)); break;
		case Kind::arr: st.bind(k, encode_array(rec, f)); break;
		case Kind::str: st.bind(k, std::string((const char *)rec + f.offset, strnlen((const char *)rec + f.offset, f.size))); break;
		case Kind::raw: st.bind_blob(k, rec + f.offset, f.size); break;
		}
	}
}

/* reads columns first, first+1, ... into the fields of <rec> */
bool read_fields(Db &db, Stmt &st, int first, unsigned char *rec, const Field *fs, size_t n)
{
	for (size_t i = 0; i<n; i++)
	{
		const Field &f = fs[i];
		int k = first + (int)i;

		switch (f.kind)
		{
		case Kind::num:
			put_elem(rec + f.offset, f.elem, st.int64(k));
			break;
		case Kind::arr:
			if (!decode_array(st.text(k), rec, f))
			{
				xlog("ERROR: database %s: column %s: not an array of %zu numbers",
				     db.path().c_str(), f.column, f.size / elem_size(f.elem));
				return(false);
			}
			break;
		case Kind::str:
		{
			std::string s = st.text(k);

			memset(rec + f.offset, 0, f.size);
			memcpy(rec + f.offset, s.data(), s.size()<f.size ? s.size() : f.size);
			break;
		}
		case Kind::raw:
			if (st.bytes(k)!=f.size)
			{
				xlog("ERROR: database %s: column %s: %zu bytes, expected %zu",
				     db.path().c_str(), f.column, st.bytes(k), f.size);
				return(false);
			}
			memcpy(rec + f.offset, st.blob(k), f.size);
			break;
		}
	}
	return(true);
}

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
	const size_t nc = count(char_fields), ni = count(item_fields);
	std::string set;
	int64_t id;

	for (size_t i = 0; i<nc; i++)
	{
		set += std::string(i ? ", \"" : "\"") + char_fields[i].column + "\"=excluded.\"" + char_fields[i].column + "\"";
	}
	{
		Stmt st(db, ("INSERT INTO characters (slot, " + column_list(char_fields, nc) + ") VALUES (?, " +
		             placeholders(nc) + ") ON CONFLICT(slot) DO UPDATE SET " + set).c_str());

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
	              ") VALUES (?, ?, ?, ?, " + placeholders(ni) + ")").c_str());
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
	const size_t nc = count(char_fields), ni = count(item_fields);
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
