/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * World / Records (world.cpp) and the entity handles (entity.h).
 */
#include "testutil.h"

#include <type_traits>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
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
        checked++;
    }
    CHECK(checked > 1000);

    Character none(0);
    CHECK_FALSE(none.sane());
    CHECK_FALSE(none.active());
    CHECK_FALSE(Character(MAXCHARS).sane());
    CHECK_FALSE(Item(0).sane());
    CHECK(Item(1).sane());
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
    CHECK(std::string(Character(1).his_her()) == c.his_her());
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

TEST_CASE("handles: the size of an int, trivially copyable, no mix-ups")
{
    static_assert(sizeof(Character) == sizeof(int) && sizeof(Item) == sizeof(int));
    static_assert(sizeof(CharTemplate) == sizeof(int) && sizeof(ItemTemplate) == sizeof(int));
    static_assert(sizeof(Effect) == sizeof(int) && sizeof(Tile) == sizeof(int));
    static_assert(std::is_trivially_copyable_v<CharTemplate> && std::is_trivially_copyable_v<ItemTemplate>);
    static_assert(std::is_trivially_copyable_v<Effect> && std::is_trivially_copyable_v<Tile>);
    static_assert(!std::is_convertible_v<int, CharTemplateId> && !std::is_convertible_v<int, EffectId>);
    static_assert(!std::is_convertible_v<CharTemplateId, CharId> && !std::is_convertible_v<ItemTemplateId, ItemId>);
    static_assert(!std::is_convertible_v<int, Tile>);
    CHECK(true);
}

TEST_CASE("template handles: sane() is the IS_SANE*TEMPLATE range, the links from live records")
{
    OpenWorld w;

    for (int n : {-1, 0, 1, 2, MAXTCHARS - 1, MAXTCHARS, MAXTCHARS + 1, 70000}) {
        CHECK(CharTemplate(n).sane() == (n > 0 && n < MAXTCHARS));
    }
    for (int n : {-1, 0, 1, 2, MAXTITEM - 1, MAXTITEM, MAXTITEM + 1, 70000}) {
        CHECK(ItemTemplate(n).sane() == (n > 0 && n < MAXTITEM));
    }

    int chars = 0, items = 0, used_ct = 0, used_it = 0;
    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);
        if (!c.used() || !c->temp) {
            continue;
        }
        CHECK(c.tmpl().nr() == v(world.chars[n].temp));
        CHECK(&c.tmpl().rec() == &world.char_templates[world.chars[n].temp]);
        CHECK(c.tmpl().sane());
        chars++;
    }
    for (int n = 1; n < MAXITEM; n++) {
        Item i(n);
        if (!i.used() || !i->temp) {
            continue;
        }
        CHECK(i.tmpl().nr() == v(world.items[n].temp));
        CHECK(i.tmpl().driver() == world.item_templates[world.items[n].temp].driver);
        items++;
    }
    for (int n = 1; n < MAXTCHARS; n++) {
        CharTemplate t(n);
        CHECK(t.used() == (world.char_templates[n].used != USE_EMPTY));
        CHECK(t.has(CF_RESPAWN) == ((world.char_templates[n].flags & CF_RESPAWN) != 0));
        used_ct += t.sane_used();
    }
    for (int n = 1; n < MAXTITEM; n++) {
        ItemTemplate t(n);
        CHECK(t.sane_used() == (world.item_templates[n].used != USE_EMPTY));
        CHECK(t.has(IF_TAKE) == ((world.item_templates[n].flags & IF_TAKE) != 0));
        used_it += t.used();
    }
    CHECK(chars > 1000);
    CHECK(items > 1000);
    CHECK(used_ct > 100);
    CHECK(used_it > 100);
    CHECK(CharTemplate(5) == CharTemplate(CharTemplateId(5)));
    CHECK_FALSE(bool(ItemTemplate()));
}

TEST_CASE("Effect handle: used(), type(), data()/set_data()")
{
    OpenWorld w;

    CHECK_FALSE(Effect(0).sane());
    CHECK(Effect(1).sane());
    CHECK(Effect(MAXEFFECT - 1).sane());
    CHECK_FALSE(Effect(MAXEFFECT).sane());

    Effect e(MAXEFFECT - 1);
    struct effect old = world.effects[e.nr()];

    world.effects[e.nr()].used = USE_ACTIVE;
    world.effects[e.nr()].type = FX_TELEPORTMIST;
    e.set_data(FXD_CHAR, 0xfffffff0u); /* unsigned, as the record */
    CHECK(e.sane_used());
    CHECK(e.type() == FX_TELEPORTMIST);
    CHECK(e.data(FXD_CHAR) == 0xfffffff0u);
    CHECK(v(world.effects[e.nr()].data[FXD_CHAR]) == 0xfffffff0u);
    CHECK(v(e->duration) == v(world.effects[e.nr()].duration));
    world.effects[e.nr()] = old;

    int checked = 0;
    for (int n = 1; n < MAXEFFECT; n++) {
        Effect f(n);
        CHECK(f.used() == (world.effects[n].used != USE_EMPTY));
        CHECK(f.type() == world.effects[n].type);
        CHECK(f.data(9) == v(world.effects[n].data[9]));
        checked++;
    }
    CHECK(checked == MAXEFFECT - 1);
}

TEST_CASE("Tile handle: x/y round trip, sane(), flags and what stands on it")
{
    OpenWorld w;

    for (auto [x, y] : {std::pair{0, 0}, {1, 0}, {0, 1}, {MAPX - 1, 0}, {17, 513}, {MAPX - 1, MAPY - 1}}) {
        Tile t = Tile::at(x, y);
        CHECK(t.nr() == XY2M(x, y));
        CHECK(t.x() == x);
        CHECK(t.y() == y);
        CHECK(t.sane());
        CHECK(&t.rec() == &world.map[XY2M(x, y)]);
    }
    CHECK_FALSE(Tile(-1).sane());
    CHECK_FALSE(Tile(MAPX * MAPY).sane());
    CHECK(Tile(5) == Tile::at(5, 0));

    int chars = 0, items = 0, flags = 0;
    for (int m = 0; m < MAPX * MAPY; m++) {
        Tile t(m);
        if (world.map[m].ch) {
            CHECK(t.character().nr() == v(world.map[m].ch));
            CHECK(t.character().pos() == m); /* a character stands where the map says */
            chars++;
        }
        if (world.map[m].it) {
            CHECK(t.item().nr() == v(world.map[m].it));
            items++;
        }
        CHECK(t.to_character().nr() == v(world.map[m].to_ch));
        if (t.has(MF_MOVEBLOCK) != ((world.map[m].flags & MF_MOVEBLOCK) != 0)) {
            flags++;
        }
    }
    CHECK(chars > 500);
    CHECK(items > 1000);
    CHECK(flags == 0);
}

TEST_CASE("Player / Npc / Corpse: every sane character is exactly one kind; the checked conversions")
{
    OpenWorld w;
    static_assert(std::is_trivially_copyable_v<Player> && std::is_trivially_copyable_v<Npc>);
    static_assert(std::is_trivially_copyable_v<Corpse> && !std::is_polymorphic_v<Player>);
    static_assert(std::is_base_of_v<Character, Player> && std::is_base_of_v<Character, Corpse>);
    static_assert(!std::is_constructible_v<Player, Character> && !std::is_constructible_v<Npc, int>);

    int players = 0, npcs = 0, corpses = 0;
    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);
        if (!c.used()) {
            continue;
        }
        Player p = c.as_player();
        Npc np = c.as_npc();
        Corpse b = c.as_corpse();

        CHECK((bool)p + (bool)np + (bool)b == 1);
        CHECK(bool(p) == c.is_player());
        CHECK(bool(b) == c.is_body());
        CHECK((c.sane() && !c.is_player()) == (bool(np) || bool(b))); /* the old IS_SANENPC: corpses count as NPCs */
        if (p) {
            CHECK(p == c);
            CHECK(Player::from(c).nr() == n);
            CHECK(p.online() == (world.chars[n].player != 0));
            players++;
        }
        if (np) {
            CHECK(Npc::from(c).nr() == n);
            npcs++;
        }
        if (b) {
            CHECK(Corpse::from(c).was_player() == (world.chars[n].data[CHD_BODY_PLAYER] != 0));
            CHECK(b.age() == v(world.chars[n].data[CHD_BODY_AGE]));
            corpses++;
        }
    }
    CHECK(players >= 2);
    CHECK(npcs > 1000);
    CHECK_FALSE(Character(0).as_player());
    CHECK_FALSE(Character(MAXCHARS).as_npc());
    CHECK_FALSE(Character(-1).as_corpse());
    INFO("corpses in the test world: " << corpses);
}

TEST_CASE("Player::session(): the connection while logged in, none otherwise")
{
    OpenWorld w;
    Player p = Character(1).as_player();

    REQUIRE(p);
    unsigned int old = world.chars[1].player;

    world.chars[1].player = 0;
    CHECK_FALSE(p.online());
    CHECK(p.session() == nullptr);
    world.chars[1].player = MAXPLAYER - 1;
    CHECK(p.online());
    CHECK(p.session() == &game().net.connection(MAXPLAYER - 1));
    world.chars[1].player = MAXPLAYER; /* a bad number gives no connection */
    CHECK(p.session() == nullptr);
    world.chars[1].player = old;
}

TEST_CASE("Corpse: a dead character's body says whether it was a player and how long it lies")
{
    OpenWorld w;
    int n = 0;

    for (int i = 1; i < MAXCHARS; i++) {
        if (world.chars[i].used == USE_EMPTY) {
            n = i;
            break;
        }
    }
    REQUIRE(n);
    world.chars[n].used = USE_ACTIVE;
    world.chars[n].flags = CF_BODY;
    world.chars[n].data[CHD_BODY_PLAYER] = 1;
    world.chars[n].data[CHD_BODY_AGE] = 77;

    Corpse b = Character(n).as_corpse();
    REQUIRE(b);
    CHECK(b.was_player());
    CHECK(b.age() == 77);
    CHECK_FALSE(Character(n).as_npc());
    CHECK_FALSE(Character(n).as_player());
    world.chars[n].flags = 0;
    CHECK(Character(n).as_npc());
    CHECK_FALSE(Character(n).as_corpse());
    world.chars[n] = {};
}

TEST_CASE("Hand: an item, money or nothing under the cursor, each only as itself")
{
    OpenWorld w;
    Character c(1), d(2);
    unsigned int old = c->citem, old_d = d->citem;

    c.hand().clear();
    CHECK(c.hand().empty());
    CHECK_FALSE(c.hand().item());
    CHECK(c.hand().money() == 0);
    CHECK_FALSE(c.hand().holds_money());

    c.hand().hold(Item(1234));
    CHECK_FALSE(c.hand().empty());
    CHECK(c.hand().item().nr() == 1234);
    CHECK(c.hand().holds(Item(1234)));
    CHECK_FALSE(c.hand().holds(Item(1235)));
    CHECK(c.hand().money() == 0);
    CHECK(c.hand().raw() == 1234u);

    c.hand().hold_money(500); /* 5 gold */
    CHECK_FALSE(c.hand().empty());
    CHECK_FALSE(c.hand().item());
    CHECK_FALSE(c.hand().holds(Item(500)));
    CHECK(c.hand().holds_money());
    CHECK(c.hand().money() == 500);
    CHECK(c.hand().raw() == (0x80000000u | 500)); /* the stored form, as world.db keeps it */

    c.hand().hold_money(0); /* no money is nothing */
    CHECK(c.hand().empty());

    c.hand().hold_marker(0x40000000 | 8);
    CHECK(c.hand().marker() == (0x40000000 | 8));
    CHECK_FALSE(c.hand().holds_money());

    c.hand().hold_money(77);
    c.hand().move_to(d.hand());
    CHECK(c.hand().empty());
    CHECK(d.hand().money() == 77);

    c.hand().hold(Item());
    CHECK(c.hand().empty());

    c->citem = old;
    d->citem = old_d;
}
