/*
 * Players to and from world.db (player_db.h): every byte of the records
 * survives (random records prove the field tables cover the whole
 * struct), items come back to their places, and a whole world round-trips.
 */
#include "testutil.h"

#include <cstring>
#include <random>

#include "db.h"
#include "db_schema.h"
#include "player_db.h"
#include "server.h"

namespace {

/* the four strings lose the bytes after their NUL in the database */
void zero_after_nul(char *s, size_t size)
{
	size_t n = strnlen(s, size);

	memset(s + n, 0, size - n);
}

void normalise(struct character &c)
{
	zero_after_nul(c.name, sizeof(c.name));
	zero_after_nul(c.reference, sizeof(c.reference));
	zero_after_nul(c.description, sizeof(c.description));
	zero_after_nul(c.passwd, sizeof(c.passwd));
}

void normalise(struct item &x)
{
	zero_after_nul(x.name, sizeof(x.name));
	zero_after_nul(x.reference, sizeof(x.reference));
	zero_after_nul(x.description, sizeof(x.description));
}

template<typename T>
void randomise(T &rec, std::mt19937 &rng)
{
	unsigned char *p = (unsigned char *)&rec;

	for (size_t i = 0; i<sizeof(T); i++)
	{
		p[i] = (unsigned char)rng();
	}
}

struct TestDb
{
	Db db;

	TestDb()
	{
		std::string msg;

		REQUIRE(db.open("world.db", true));
		REQUIRE(db_migrate(db, msg));
	}
};

int free_char_slot()
{
	for (int cn = MAXCHARS - 1; cn>0; cn--)
	{
		if (world.chars[cn].used==USE_EMPTY)
		{
			return(cn);
		}
	}
	return(0);
}

} // namespace

TEST_CASE("player_db: a random record and its items survive save and load byte for byte")
{
	OpenWorld w;
	TestDb t;
	std::mt19937 rng(12345);
	int cn = free_char_slot();
	struct character c;
	struct item items[4];
	int nr[4];

	REQUIRE(cn>0);
	randomise(c, rng);
	c.used = USE_ACTIVE;
	c.flags = CF_PLAYER | (1ull<<63);       /* the top bit too */
	memset(c.item, 0, sizeof(c.item));
	memset(c.worn, 0, sizeof(c.worn));
	memset(c.spell, 0, sizeof(c.spell));
	memset(c.depot, 0, sizeof(c.depot));
	normalise(c);

	/* one item in each kind of place: inventory 3, worn 7, depot 61, hand */
	for (int i = 0; i<4; i++)
	{
		randomise(items[i], rng);
		items[i].used = USE_ACTIVE;
		items[i].carried = (unsigned short)cn;
		normalise(items[i]);
		nr[i] = 0;
		for (int in = MAXITEM - 1 - i * 10; in>0; in--)
		{
			if (world.items[in].used==USE_EMPTY)
			{
				nr[i] = in;
				break;
			}
		}
		REQUIRE(nr[i]>0);
		world.items[nr[i]] = items[i];
	}
	c.item[3] = (unsigned int)nr[0];
	c.worn[7] = (unsigned int)nr[1];
	c.depot[61] = (unsigned int)nr[2];
	c.citem = (unsigned int)nr[3];
	world.chars[cn] = c;

	REQUIRE(player_db_save(t.db, cn));
	{
		Stmt st(t.db, "SELECT count(*), group_concat(place) FROM items");
		REQUIRE(st.step());
		CHECK(st.integer(0)==4);
	}
	{
		/* arrays are JSON: attrib is 5 rows of 6 */
		Stmt st(t.db, "SELECT json_array_length(attrib), json_array_length(attrib, '$[0]'), "
		              "json_array_length(data), name FROM characters WHERE slot=?");
		st.bind(1, (int64_t)cn);
		REQUIRE(st.step());
		CHECK(st.integer(0)==5);
		CHECK(st.integer(1)==6);
		CHECK(st.integer(2)==100);
		CHECK(st.text(3)==std::string(c.name, strnlen(c.name, sizeof(c.name))));
	}

	/* scramble the slot and its items, then load */
	for (int i = 0; i<4; i++)
	{
		world.items[nr[i]].used = USE_EMPTY;
	}
	memset(&world.chars[cn], 0x5a, sizeof(struct character));
	world.chars[cn].used = USE_EMPTY;
	REQUIRE(player_db_load(t.db, cn));

	CHECK(memcmp(&world.chars[cn], &c, sizeof(c))==0);      /* item numbers came back too */
	for (int i = 0; i<4; i++)
	{
		INFO("item " << i);
		CHECK(memcmp(&world.items[nr[i]], &items[i], sizeof(struct item))==0);
	}

	/* saving again replaces the row and its items (same id) */
	REQUIRE(player_db_save(t.db, cn));
	Stmt st(t.db, "SELECT count(*) FROM characters WHERE slot=?");
	st.bind(1, (int64_t)cn);
	REQUIRE(st.step());
	CHECK(st.integer(0)==1);
}

TEST_CASE("player_db: money in the hand stays money; a taken item number is replaced")
{
	OpenWorld w;
	TestDb t;
	int cn = free_char_slot(), in = 0, other = 0;

	REQUIRE(cn>0);
	world.chars[cn] = world.char_templates[1];
	world.chars[cn].used = USE_ACTIVE;
	world.chars[cn].flags |= CF_PLAYER;
	world.chars[cn].citem = 0x80000000 | 1234;          /* 12G 34S in the hand */
	for (int n = MAXITEM - 1; n>0 && !in; n--)
	{
		if (world.items[n].used==USE_EMPTY)
		{
			in = n;
		}
	}
	world.items[in] = world.item_templates[1];
	world.items[in].used = USE_ACTIVE;
	world.items[in].carried = (unsigned short)cn;
	world.chars[cn].item[0] = (unsigned int)in;
	REQUIRE(player_db_save(t.db, cn));

	/* someone else takes the item number meanwhile */
	world.items[in].carried = 0;        /* now somebody else's */
	world.chars[cn].item[0] = 0;
	REQUIRE(player_db_load(t.db, cn));
	other = (int)world.chars[cn].item[0];
	CHECK(other>0);
	CHECK(other!=in);
	CHECK(v(world.items[other].carried)==cn);
	CHECK(v(world.chars[cn].citem)==(0x80000000u | 1234));
	CHECK(v(world.items[in].used)==USE_ACTIVE);         /* the other one is untouched */
}

TEST_CASE("player_db: the world's players round-trip through the database")
{
	OpenWorld w;
	TestDb t;
	std::string msg;
	std::vector<struct character> chars(world.chars.data(), world.chars.data() + MAXCHARS);
	std::vector<struct item> items(world.items.data(), world.items.data() + MAXITEM);
	int players = 0;

	for (int cn = 1; cn<MAXCHARS; cn++)
	{
		players += player_db_wanted(cn);
	}
	REQUIRE(players>0);
	REQUIRE(player_db_import(t.db, msg));
	CHECK(msg.find(std::to_string(players) + " players")==0);

	/* lose them: the slots empty, their items gone */
	for (int cn = 1; cn<MAXCHARS; cn++)
	{
		if (player_db_wanted(cn))
		{
			for (int m = 0; m<40; m++)
			{
				world.items[world.chars[cn].item[m]].used = USE_EMPTY;     /* 0 = item 0, unused anyway */
			}
			for (int m = 0; m<20; m++)
			{
				world.items[world.chars[cn].worn[m]].used = USE_EMPTY;
			}
			for (int m = 0; m<62; m++)
			{
				world.items[world.chars[cn].depot[m]].used = USE_EMPTY;
			}
			world.chars[cn].used = USE_EMPTY;
		}
	}
	REQUIRE(player_db_export(t.db, msg));
	CHECK(msg.find(std::to_string(players) + " players loaded")==0);

	for (int cn = 1; cn<MAXCHARS; cn++)
	{
		struct character a = chars[cn], b = world.chars[cn];

		normalise(a);
		normalise(b);
		INFO("character " << cn);
		CHECK(memcmp(&a, &b, sizeof(a))==0);
	}
	for (int in = 1; in<MAXITEM; in++)
	{
		struct item a = items[in], b = world.items[in];

		normalise(a);
		normalise(b);
		INFO("item " << in);
		CHECK(memcmp(&a, &b, sizeof(a))==0);
	}
}

TEST_CASE("cli: import-dat and export-dat")
{
	TempDir d;
	std::string out, err;

	copy_world(d.path);
	CHECK(run_cli({ "--data-dir", d.path.string(), "import-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("players with")!=std::string::npos);
	CHECK(run_cli({ "--data-dir", d.path.string(), "export-dat", "--yes" }, &out, &err)==0);
	CHECK(out.find("players loaded")!=std::string::npos);
}
