/*
 * World / MappedFile (world.cpp) and the entity handles (entity.h).
 */
#include "testutil.h"

#include <type_traits>

#include "server.h"
#include "world.h"

namespace {

struct Rec
{
	int a;
	char text[12];
};

}

TEST_CASE("MappedFile: a missing file is created and filled with the template")
{
	TempDir d;
	MappedFile<Rec> f;
	Rec fill = { 7, "fill" };
	std::string path = (d.path / "new.dat").string();

	REQUIRE(f.map(path.c_str(), 10, &fill));
	CHECK(f.count()==10);
	CHECK(fs::file_size(path)==10 * sizeof(Rec));
	CHECK(f[9].a==7);
	CHECK(std::string(f[9].text)=="fill");

	f[3].a = 42;                /* shared: the file sees it */
	CHECK(f.sync(true));
	f.unmap();
	CHECK_FALSE(f.is_mapped());

	MappedFile<Rec> again;
	REQUIRE(again.map(path.c_str(), 10, nullptr, MappedRegion::Create::no));
	CHECK(again[3].a==42);
}

TEST_CASE("MappedFile: a short file is extended, zeros by default")
{
	TempDir d;
	std::string path = (d.path / "short.dat").string();
	Rec one = { 5, "x" };

	write_file(path, std::string((const char *)&one, sizeof(one)));
	MappedFile<Rec> f;
	REQUIRE(f.map(path.c_str(), 4));
	CHECK(f[0].a==5);            /* kept */
	CHECK(f[3].a==0);            /* appended zeros */
	CHECK(fs::file_size(path)==4 * sizeof(Rec));
}

TEST_CASE("MappedFile: Create::no refuses missing or too small files")
{
	TempDir d;
	std::string missing = (d.path / "missing.dat").string(), small = (d.path / "small.dat").string();
	MappedFile<Rec> f;
	std::string err;

	err = capture_stderr([&] { CHECK_FALSE(f.map(missing.c_str(), 1, nullptr, MappedRegion::Create::no)); });
	CHECK(err.find("missing.dat")!=std::string::npos);
	CHECK_FALSE(fs::exists(missing));       /* not created */

	write_file(small, "tiny");
	err = capture_stderr([&] { CHECK_FALSE(f.map(small.c_str(), 2, nullptr, MappedRegion::Create::no)); });
	CHECK(err.find("too small")!=std::string::npos);
	CHECK(fs::file_size(small)==4);         /* not extended */
}

TEST_CASE("World: open maps all seven files")
{
	OpenWorld w;

	CHECK(world.chars.count()==MAXCHARS);
	CHECK(world.char_templates.count()==MAXTCHARS);
	CHECK(world.items.count()==MAXITEM);
	CHECK(world.item_templates.count()==MAXTITEM);
	CHECK(world.effects.count()==MAXEFFECT);
	CHECK(world.map.bytes()==MAPSIZE);
	CHECK(world.globals.bytes()==sizeof(struct global));
	CHECK(&world.globals->ticker==&world.globals[0].ticker);

	world.close();
	CHECK_FALSE(world.chars.is_mapped());
	CHECK_FALSE(world.globals.is_mapped());
	REQUIRE(world.open());      /* OpenWorld closes it again */
}

TEST_CASE("World: a new world is built from nothing (like the original load())")
{
	TempDir d;
	Cwd here(d.path);

	fs::create_directories(".dat");
	REQUIRE(world.open());
	CHECK(fs::file_size(".dat/char.dat")==CHARSIZE);
	CHECK(fs::file_size(".dat/map.dat")==MAPSIZE);
	CHECK(v(world.map[0].sprite)==SPR_GROUND1);      /* the fill record */
	world.close();
}

TEST_CASE("CharId / ItemId: range checks and no implicit conversions")
{
	static_assert(!std::is_convertible_v<int, CharId>);
	static_assert(!std::is_convertible_v<CharId, ItemId>);
	static_assert(!std::is_convertible_v<ItemId, CharId>);

	CHECK_FALSE(CharId(0).sane());
	CHECK(CharId(1).sane());
	CHECK(CharId(MAXCHARS - 1).sane());
	CHECK_FALSE(CharId(MAXCHARS).sane());
	CHECK_FALSE(CharId(-5).sane());
	CHECK(ItemId(MAXITEM - 1).sane());
	CHECK_FALSE(ItemId(MAXITEM).sane());
	CHECK(CharId(3)==CharId(3));
	CHECK_FALSE(bool(CharId(0)));
	CHECK(bool(CharId(4)));
}

TEST_CASE("Character / Item handles agree with the records for the whole world")
{
	OpenWorld w;
	int checked = 0;

	for (int n = 1; n<MAXCHARS; n++)
	{
		Character c(n);

		if (!c.used())
		{
			continue;
		}
		CHECK(c.is_player()==((world.chars[n].flags & CF_PLAYER)!=0));
		CHECK(c.is_body()==((world.chars[n].flags & CF_BODY)!=0));
		CHECK(c.group()==v(world.chars[n].data[CHD_GROUP]));
		CHECK(c.pos()==world.chars[n].x + world.chars[n].y * MAPX);
		CHECK(c.active()==(world.chars[n].used==USE_ACTIVE));
		CHECK(c.is_companion()==(world.chars[n].temp==CT_COMPANION));
		/* the IS_* macros are the methods now */
		CHECK(IS_PLAYER(n)==c.is_player());
		CHECK(IS_SANENPC(n)==!c.is_player());
		CHECK(CHPOSM(n)==c.pos());
		checked++;
	}
	CHECK(checked>1000);

	Character none(0);
	CHECK_FALSE(none.sane());
	CHECK_FALSE(none.active());
	CHECK_FALSE(IS_SANECHAR(MAXCHARS));
	CHECK_FALSE(IS_SANEITEM(0));
	CHECK(IS_SANEITEM(1));
}

TEST_CASE("Character: data()/set_data() and the named slots")
{
	OpenWorld w;
	Character c(1);
	int old = c.data(CHD_BANK);

	c.set_data(CHD_BANK, old + 123);
	CHECK(v(world.chars[1].data[CHD_BANK])==old + 123);
	CHECK(c.data(CHD_BANK)==old + 123);
	c.set_data(CHD_BANK, old);
	CHECK(v(c->x)==v(world.chars[1].x));                   /* operator-> reaches the record */
	CHECK(std::string(c.he_she())==(c.is_female() ? "she" : "he"));
	CHECK(std::string(HIS_HER(1))==c.his_her());
}

TEST_CASE("Item handle: carried(), driver(), data()")
{
	OpenWorld w;
	int found = 0;

	for (int n = 1; n<MAXITEM && found<50; n++)
	{
		Item i(n);

		if (!i.used())
		{
			continue;
		}
		CHECK(i.driver()==world.items[n].driver);
		CHECK(i.carried().nr()==v(world.items[n].carried));
		CHECK(i.data(0)==v(world.items[n].data[0]));
		found++;
	}
	CHECK(found==50);
}
