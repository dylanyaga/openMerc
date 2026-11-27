/*
 * World / Records (world.cpp) and the entity handles (entity.h).
 */
#include "testutil.h"

#include <type_traits>

#include "core/server.h"
#include "core/world.h"
#include "app/app.h"

namespace {

struct Rec {
    int a;
    char text[12];
};

} // namespace

TEST_CASE("Records: allocated zeroed or filled with a record, released")
{
    Records<Rec> f;
    Rec fill = {7, "fill"};

    REQUIRE(f.allocate(10, &fill));
    CHECK(f.count() == 10);
    CHECK(f.bytes() == 10 * sizeof(Rec));
    CHECK(f[9].a == 7);
    CHECK(std::string(f[9].text) == "fill");
    REQUIRE(f.allocate(4)); /* again: a new, zeroed array */
    CHECK(f.count() == 4);
    CHECK(f[3].a == 0);
    f.release();
    CHECK_FALSE(f.is_open());
    CHECK(f.bytes() == 0);
}

TEST_CASE("World: create makes all seven arrays, the map plain ground")
{
    OpenWorld w;

    world.close();
    CHECK_FALSE(world.is_open());
    REQUIRE(world.create());
    CHECK(world.is_open());
    CHECK(world.chars.count() == MAXCHARS);
    CHECK(world.char_templates.count() == MAXTCHARS);
    CHECK(world.items.count() == MAXITEM);
    CHECK(world.item_templates.count() == MAXTITEM);
    CHECK(world.effects.count() == MAXEFFECT);
    CHECK(world.map.bytes() == MAPSIZE);
    CHECK(world.globals.bytes() == sizeof(struct global));
    CHECK(&world.globals->ticker == &world.globals[0].ticker);
    CHECK(v(world.map[0].sprite) == SPR_GROUND1); /* the original's fill record */
    CHECK(v(world.map[MAPX * MAPY - 1].sprite) == SPR_GROUND1);
    CHECK(v(world.chars[1].used) == USE_EMPTY);
}

TEST_CASE("World: write_image and read_image are the .dat files")
{
    OpenWorld w;
    TempDir d;
    std::string dir = (d.path / "img").string();

    world.chars[5].gold = 12345;
    REQUIRE(world.write_image(dir.c_str()));
    CHECK(fs::file_size(dir + "/char.dat") == CHARSIZE);
    CHECK(fs::file_size(dir + "/map.dat") == MAPSIZE);
    CHECK(fs::file_size(dir + "/global.dat") == sizeof(struct global));
    std::string before = read_file(dir + "/item.dat");

    world.chars[5].gold = 0;
    world.items[3].value = 99;
    REQUIRE(world.read_image(dir.c_str()));
    CHECK(v(world.chars[5].gold) == 12345);
    CHECK(read_file(dir + "/item.dat") == before);
    CHECK(v(world.items[3].value) != 99u);

    /* longer files are fine (the old repo's global.dat was 4 KB), short ones not */
    write_file(dir + "/global.dat", read_file(dir + "/global.dat") + std::string(4096, '\0'));
    CHECK(world.read_image(dir.c_str()));
    write_file(dir + "/effect.dat", "short");
    app().log.open(nullptr, false); /* the log to stdout (another test may have left a file open) */
    std::string out = capture_stdout([&] { CHECK_FALSE(world.read_image(dir.c_str())); });
    CHECK(out.find("effect.dat") != std::string::npos);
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
    CHECK(CharId(3) == CharId(3));
    CHECK_FALSE(bool(CharId(0)));
    CHECK(bool(CharId(4)));
}

TEST_CASE("Character / Item handles agree with the records for the whole world")
{
    OpenWorld w;
    int checked = 0;

    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);

        if (!c.used()) {
            continue;
        }
        CHECK(c.is_player() == ((world.chars[n].flags & CF_PLAYER) != 0));
        CHECK(c.is_body() == ((world.chars[n].flags & CF_BODY) != 0));
        CHECK(c.group() == v(world.chars[n].data[CHD_GROUP]));
        CHECK(c.pos() == world.chars[n].x + world.chars[n].y * MAPX);
        CHECK(c.active() == (world.chars[n].used == USE_ACTIVE));
        CHECK(c.is_companion() == (world.chars[n].temp == CT_COMPANION));
        /* the IS_* macros are the methods now */
        CHECK(IS_PLAYER(n) == c.is_player());
        CHECK(IS_SANENPC(n) == !c.is_player());
        CHECK(CHPOSM(n) == c.pos());
        checked++;
    }
    CHECK(checked > 1000);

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
    CHECK(v(world.chars[1].data[CHD_BANK]) == old + 123);
    CHECK(c.data(CHD_BANK) == old + 123);
    c.set_data(CHD_BANK, old);
    CHECK(v(c->x) == v(world.chars[1].x)); /* operator-> reaches the record */
    CHECK(std::string(c.he_she()) == (c.is_female() ? "she" : "he"));
    CHECK(std::string(HIS_HER(1)) == c.his_her());
}

TEST_CASE("Item handle: carried(), driver(), data()")
{
    OpenWorld w;
    int found = 0;

    for (int n = 1; n < MAXITEM && found < 50; n++) {
        Item i(n);

        if (!i.used()) {
            continue;
        }
        CHECK(i.driver() == world.items[n].driver);
        CHECK(i.carried().nr() == v(world.items[n].carried));
        CHECK(i.data(0) == v(world.items[n].data[0]));
        found++;
    }
    CHECK(found == 50);
}
