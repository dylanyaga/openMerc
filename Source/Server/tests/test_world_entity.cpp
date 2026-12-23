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
#include "fixture.h"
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
    BlankWorld w;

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

TEST_CASE("World: write_image writes one raw file per table")
{
    BlankWorld w;
    TempDir d;
    std::string dir = (d.path / "img").string();

    world.chars[5].gold = 12345;
    REQUIRE(world.write_image(dir.c_str()));
    CHECK(fs::file_size(dir + "/char.dat") == CHARSIZE);
    CHECK(fs::file_size(dir + "/map.dat") == MAPSIZE);
    CHECK(fs::file_size(dir + "/global.dat") == sizeof(struct global));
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

TEST_CASE("Character and Item handles say what is in the records")
{
    BlankWorld w;
    Character ann = make_player({.name = "Ann", .kindred = KIN_MERCENARY | KIN_FEMALE}),
              ghost = make_npc({.name = "Ghost", .x = ARENA_X + 1});
    Item sword = carry_item(ann, Carried::pack, 0, {.driver = IDR_DOOR});

    CHECK(ann.is_player());
    CHECK_FALSE(ghost.is_player());
    CHECK_FALSE(ghost.is_body());
    world.chars[ghost.nr()].flags |= CF_BODY;
    CHECK(ghost.is_body());
    CHECK_FALSE(ghost.is_companion());
    world.chars[ghost.nr()].temp = CT_COMPANION;
    CHECK(ghost.is_companion());
    world.chars[ann.nr()].any.group = 9;
    CHECK(ann.group() == 9);
    CHECK(ann.pos() == ARENA_X + ARENA_Y * MAPX);
    CHECK(ann.active());
    world.chars[ann.nr()].used = USE_NONACTIVE;
    CHECK_FALSE(ann.active());
    CHECK(ann.used());
    ann->player.bank = 123; /* operator-> reaches the record */
    CHECK(world.chars[ann.nr()].player.bank == 123);
    CHECK(std::string(ann.he_she()) == "she");
    CHECK(std::string(ann.his_her()) == "her");
    ann->kindred |= KIN_MALE;
    ann->kindred &= ~KIN_FEMALE;
    CHECK(std::string(ann.he_she()) == "he");

    CHECK(sword.driver() == IDR_DOOR);
    CHECK(sword.carried() == ann);
    sword.set_data(3, 77);
    CHECK(sword.data(3) == 77u);
    CHECK(world.items[sword.nr()].data[3] == 77u);

    Character none(0);
    CHECK_FALSE(none.sane());
    CHECK_FALSE(none.active());
    CHECK_FALSE(Character(MAXCHARS).sane());
    CHECK_FALSE(Item(0).sane());
    CHECK(Item(1).sane());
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
    BlankWorld w;

    for (int n : {-1, 0, 1, 2, MAXTCHARS - 1, MAXTCHARS, MAXTCHARS + 1, 70000}) {
        CHECK(CharTemplate(n).sane() == (n > 0 && n < MAXTCHARS));
    }
    for (int n : {-1, 0, 1, 2, MAXTITEM - 1, MAXTITEM, MAXTITEM + 1, 70000}) {
        CHECK(ItemTemplate(n).sane() == (n > 0 && n < MAXTITEM));
    }

    Character rat = make_npc({.name = "Rat"});
    Item sword = make_item({.name = "sword", .driver = IDR_DOOR, .x = ARENA_X, .y = ARENA_Y + 1});

    CHECK(rat.tmpl().nr() == FIXTURE_CHAR_TEMPLATE);
    CHECK(&rat.tmpl().rec() == &world.char_templates[FIXTURE_CHAR_TEMPLATE]);
    CHECK(sword.tmpl().nr() == FIXTURE_ITEM_TEMPLATE);
    CHECK(sword.tmpl().driver() == IDR_DOOR);
    CHECK(sword.tmpl().has(IF_TAKE));
    CHECK(sword.tmpl().sane_used());
    CHECK_FALSE(CharTemplate(7).used());
    define_char_template(7, {.flags = CF_RESPAWN});
    CHECK(CharTemplate(7).sane_used());
    CHECK(CharTemplate(7).has(CF_RESPAWN));
    CHECK_FALSE(ItemTemplate(7).sane_used());
    CHECK(CharTemplate(5) == CharTemplate(CharTemplateId(5)));
    CHECK_FALSE(bool(ItemTemplate()));
}

TEST_CASE("Effect handle: used(), type(), data()/set_data()")
{
    BlankWorld w;

    CHECK_FALSE(Effect(0).sane());
    CHECK(Effect(1).sane());
    CHECK(Effect(MAXEFFECT - 1).sane());
    CHECK_FALSE(Effect(MAXEFFECT).sane());

    Effect e(MAXEFFECT - 1);

    CHECK_FALSE(e.used());
    world.effects[e.nr()].used = USE_ACTIVE;
    world.effects[e.nr()].type = FX_TELEPORTMIST;
    world.effects[e.nr()].duration = 9;
    e.set_data(FXD_CHAR, 0xfffffff0u); /* unsigned, as the record */
    CHECK(e.sane_used());
    CHECK(e.type() == FX_TELEPORTMIST);
    CHECK(e.data(FXD_CHAR) == 0xfffffff0u);
    CHECK(world.effects[e.nr()].data[FXD_CHAR] == 0xfffffff0u);
    CHECK(e->duration == 9u);
}

TEST_CASE("Tile handle: x/y round trip, sane(), flags and what stands on it")
{
    BlankWorld w;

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

    Character rat = make_npc({.name = "Rat"});
    Item lamp = make_item({.name = "lamp", .x = ARENA_X + 1, .y = ARENA_Y});
    Tile here = Tile::at(ARENA_X, ARENA_Y), beside = Tile::at(ARENA_X + 1, ARENA_Y);

    CHECK(here.character() == rat);
    CHECK_FALSE(here.item());
    CHECK(beside.item() == lamp);
    CHECK_FALSE(beside.character());
    beside->to_ch = (unsigned)rat.nr();
    CHECK(beside.to_character() == rat);
    CHECK_FALSE(here.has(MF_MOVEBLOCK));
    here->flags |= MF_MOVEBLOCK;
    CHECK(here.has(MF_MOVEBLOCK));
}

TEST_CASE("Player / Npc / Corpse: every character is exactly one kind; the checked conversions")
{
    BlankWorld w;
    static_assert(std::is_trivially_copyable_v<Player> && std::is_trivially_copyable_v<Npc>);
    static_assert(std::is_trivially_copyable_v<Corpse> && !std::is_polymorphic_v<Player>);
    static_assert(std::is_base_of_v<Character, Player> && std::is_base_of_v<Character, Corpse>);
    static_assert(!std::is_constructible_v<Player, Character> && !std::is_constructible_v<Npc, int>);

    Character ann = make_player({.name = "Ann"}), rat = make_npc({.name = "Rat", .x = ARENA_X + 1}),
              body = make_npc({.name = "Body", .x = ARENA_X + 2});

    body->flags |= CF_BODY;
    body->corpse.age = 5;
    for (Character c : {ann, rat, body}) {
        INFO(c->name);
        CHECK(bool(c.as_player()) == (c == ann));
        CHECK(bool(c.as_npc()) == (c == rat));
        CHECK(bool(c.as_corpse()) == (c == body));
    }
    CHECK(Player::from(ann) == ann);
    CHECK(Npc::from(rat).nr() == rat.nr());
    CHECK(Corpse::from(body).age() == 5);
    CHECK_FALSE(Character(0).as_player());
    CHECK_FALSE(Character(MAXCHARS).as_npc());
    CHECK_FALSE(Character(-1).as_corpse());
}

TEST_CASE("Player::session(): the connection while logged in, none otherwise")
{
    BlankWorld w;
    Player p = make_player({.name = "Ann"}).as_player();

    REQUIRE(p);
    p->connection = 0;
    CHECK_FALSE(p.online());
    CHECK(p.session() == nullptr);
    p->connection = MAXPLAYER - 1;
    CHECK(p.online());
    CHECK(p.session() == &game().net.connection(MAXPLAYER - 1));
    p->connection = MAXPLAYER; /* a bad number gives no connection */
    CHECK(p.session() == nullptr);
}

TEST_CASE("Corpse: a dead character's body says whether it was a player and how long it lies")
{
    BlankWorld w;
    const int n = 1;

    world.chars[n].used = USE_ACTIVE;
    world.chars[n].flags = CF_BODY;
    world.chars[n].corpse.was_player = 1;
    world.chars[n].corpse.age = 77;

    Corpse b = Character(n).as_corpse();
    REQUIRE(b);
    CHECK(b.was_player());
    CHECK(b.age() == 77);
    CHECK_FALSE(Character(n).as_npc());
    CHECK_FALSE(Character(n).as_player());
    world.chars[n].flags = 0;
    CHECK(Character(n).as_npc());
    CHECK_FALSE(Character(n).as_corpse());
}

TEST_CASE("Hand: an item, money or nothing under the cursor, each only as itself")
{
    BlankWorld w;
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
