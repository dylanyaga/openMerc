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
 * Doors and what opens them (game/items/kinds/doors.cpp, item_doors.cpp):
 * opening and closing, keys and lock picks, the Seyan'du's doors, the Black
 * Stronghold's star and circle doors with their coins, and levers.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "app/game.h"
#include "game/items/item_data.h"
#include "game/items/items.h"
#include "game/items/kinds/item_kind.h"

#include "fixture.h"
#include "client_player.h"

namespace {

constexpr int DOOR = 900, KEY = 901; /* templates of the test's own */
constexpr int X = ARENA_X + 1, Y = ARENA_Y;
constexpr unsigned long long BLOCKS = IF_MOVEBLOCK | IF_SIGHTBLOCK;

/* a player before a door in a wall. A door is shut while it blocks; `active` is what the next use makes of it: the
   kind opens an inactive door and closes an active one, and Item::use switches it then */
struct Doorway {
    BlankWorld w;
    ClientPlayer me{{.name = "Ann"}};
    Character c = me.c;
    Item door;

    explicit Doorway(int driver = IDR_DOOR)
    {
        for (int y = Y - 5; y <= Y + 5; y++) {
            if (y != Y) {
                Tile::at(X, y)->flags |= MF_MOVEBLOCK | MF_SIGHTBLOCK;
            }
        }
        define_item_template(DOOR, {.name = "door", .flags = IF_USE | IF_USESPECIAL | BLOCKS, .driver = driver});
        door = Item::create(DOOR);
        REQUIRE(door.drop_at(X, Y));
    }
    /* locked for this key */
    void lock(unsigned key)
    {
        DoorData(door).set_key(key);
        DoorData(door).set_locked(1);
    }
    /* a thing of this template in his hand or his backpack */
    Item gets(int temp, Carried where, int slot = 0)
    {
        Item it = carry_item(c, where, slot, {.name = "key"});
        it->temp = temp;
        return it;
    }
    /* he uses the door; true: it moved */
    bool use(Character who)
    {
        return item_kind(door->driver).use(who, door) != 0;
    }
    bool use()
    {
        return use(c);
    }
    bool open()
    {
        return !door.has(BLOCKS);
    }
    bool shut()
    {
        return door.has(IF_MOVEBLOCK) && door.has(IF_SIGHTBLOCK);
    }
    /* shut and to be opened again */
    void again()
    {
        door->flags |= BLOCKS;
        door->active = 0;
    }
};

} // namespace

TEST_CASE("doors: an unlocked one opens and closes for anybody, and the way and the sight through it change at once")
{
    Doorway d;
    auto through = [&] {
        const bool go = game().visibility.can_go(X - 1, Y, X + 1, Y);
        const bool see = game().visibility.can_see(d.c, X - 1, Y, X + 1, Y, 15);
        CHECK(go == see);
        return go;
    };

    CHECK_FALSE(through());
    CHECK(d.use());
    CHECK(d.open());
    CHECK(through());
    d.door->active = 1;
    CHECK(d.use());
    CHECK(d.shut());
    CHECK_FALSE(through());
    CHECK(all_told(d.me.ear).empty());
}

TEST_CASE("doors: used through the game's own way, each use turns it over")
{
    Doorway d;

    d.door->flags |= IF_USEACTIVATE | IF_USEDEACTIVATE;
    d.door->duration = 100;
    d.door.use(d.c, false);
    CHECK(d.open());
    CHECK(d.door->active == 100);
    d.door.use(d.c, false);
    CHECK(d.shut());
    CHECK(d.door->active == 0);
}

TEST_CASE("doors: one that can be seen through stays so when it is shut")
{
    Doorway d;

    world.item_templates[DOOR].flags &= ~(unsigned long long)IF_SIGHTBLOCK;
    d.door->flags &= ~(unsigned long long)BLOCKS;
    d.door->active = 1;
    CHECK(d.use());
    CHECK(d.door.has(IF_MOVEBLOCK));
    CHECK_FALSE(d.door.has(IF_SIGHTBLOCK));
}

TEST_CASE("doors: a door does not move while somebody stands in it")
{
    Doorway d;

    d.door->flags &= ~(unsigned long long)BLOCKS;
    d.door->active = 1;
    make_npc({.name = "Rat", .x = X, .y = Y});
    CHECK_FALSE(d.use());
    CHECK(d.open());
}

TEST_CASE("doors: it is heard, and light falls through it when it is open")
{
    Doorway d;
    Item lamp = make_item({.x = X - 1, .y = Y - 1});
    int noises = 0;

    lamp->light[0] = 100;
    game().map.add_light(X - 1, Y - 1, 100);
    const int dark = Tile::at(X + 1, Y + 1)->light;
    CHECK(d.use());
    CHECK(Tile::at(X + 1, Y + 1)->light > dark);
    for (const merc_Envelope &e : messages(d.me.ear)) {
        noises += e.which_body == merc_Envelope_play_sound_tag && e.body.play_sound.sample == 10;
    }
    CHECK(noises == 1);
    d.door->active = 1;
    CHECK(d.use());
    CHECK(Tile::at(X + 1, Y + 1)->light == dark);
}

TEST_CASE("doors: a locked one wants its key, in the hand or anywhere in the backpack")
{
    const struct {
        const char *name;
        int temp;
        Carried where;
        int slot;
        bool opens;
    } rows[] = {{"in the hand", KEY, Carried::hand, 0, true},
                {"in the first slot", KEY, Carried::pack, 0, true},
                {"in the last slot", KEY, Carried::pack, MAXINV - 1, true},
                {"worn", KEY, Carried::worn, 0, false},
                {"another key", KEY + 1, Carried::hand, 0, false},
                {"another key in the backpack", KEY + 1, Carried::pack, 0, false}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        Doorway d;
        Item key = d.gets(r.temp, r.where, r.slot);

        d.lock(KEY);
        CHECK(d.use() == r.opens);
        CHECK(d.open() == r.opens);
        CHECK(DoorData(d.door).locked() == !r.opens);
        CHECK(has(all_told(d.me.ear), "It's locked and you don't have the right key.") == !r.opens);
        CHECK(key->used == USE_ACTIVE); /* the key stays */
    }
}

TEST_CASE("doors: once unlocked it opens for anybody, until somebody with the key closes it")
{
    Doorway d;

    DoorData(d.door).set_key(KEY); /* it has a lock, but is not locked */
    CHECK(d.use());
    d.door->active = 1;
    CHECK(d.use());
    CHECK(DoorData(d.door).locked() == 0);
    d.again();
    CHECK(d.use());

    d.gets(KEY, Carried::hand);
    d.door->active = 1;
    CHECK(d.use());
    CHECK(DoorData(d.door).locked() == 1);
    d.again();
    d.c.hand().clear();
    CHECK_FALSE(d.use());
}

TEST_CASE("doors: the game itself opens and locks any door")
{
    Doorway d;

    d.lock(KEY);
    CHECK(d.use(Character()));
    CHECK(d.open());
    CHECK(DoorData(d.door).locked() == 0);
    d.door->active = 1;
    CHECK(d.use(Character()));
    CHECK(DoorData(d.door).locked() == 1);
}

TEST_CASE("doors: some use their key up")
{
    for (Carried where : {Carried::hand, Carried::pack}) {
        INFO("in the hand ", where == Carried::hand);
        Doorway d;
        Item key = d.gets(KEY, where, 5);

        d.lock(KEY);
        DoorData(d.door).set_keyvanish(1);
        CHECK(d.use());
        CHECK(key->used == USE_EMPTY);
        CHECK(d.c.hand().empty());
        CHECK(d.c->item[5] == 0);
        CHECK(all_told(d.me.ear) == "The key vanished.\n");
    }
}

TEST_CASE("doors: a lock pick opens it when the skill and the pick's bonus reach the lock's difficulty and the die")
{
    const struct {
        int skill, bonus, difficulty;
    } rows[] = {{40, 0, 40}, {40, 10, 40}, {59, 0, 40}, {39, 0, 40}, {30, 9, 40}, {60, 0, 40}, {200, 0, 0}};

    for (const auto &r : rows) {
        INFO("skill ", r.skill, " bonus ", r.bonus, " difficulty ", r.difficulty);
        Doorway d;
        Item pick = d.gets(KEY + 1, Carried::hand);

        pick->driver = IDR_LOCKPICK;
        pick->max_damage = 100000;
        LockpickData(pick).set_bonus((unsigned)r.bonus);
        d.c->skill[SK_LOCK][ST_TOTAL] = (unsigned char)r.skill;
        DoorData(d.door).set_pickdiff((unsigned)r.difficulty);
        for (int roll = 0; roll < 20; roll++) {
            INFO("roll ", roll);
            const bool opens = r.difficulty && r.skill + r.bonus >= r.difficulty + roll;
            d.again();
            d.lock(KEY);
            pick->current_damage = 0;
            next_roll(roll);
            CHECK(d.use() == opens);
            CHECK(d.open() == opens);
            CHECK(has(all_told(d.me.ear), "You failed to pick the lock.") == !opens);
            CHECK(pick->current_damage == 1); /* each try wears it */
        }
    }
}

TEST_CASE("doors: a lock pick helps only from the hand, and is not used by itself")
{
    Doorway d;
    Item pick = d.gets(KEY + 1, Carried::pack, 0);

    pick->driver = IDR_LOCKPICK;
    LockpickData(pick).set_bonus(100);
    DoorData(d.door).set_pickdiff(1);
    d.lock(KEY);
    CHECK_FALSE(d.use());
    CHECK(all_told(d.me.ear) == "It's locked and you don't have the right key.\n");
    CHECK(item_kind(IDR_LOCKPICK).use(d.c, pick) == 0);
    CHECK(has(all_told(d.me.ear), "Hold it under your mouse cursor and click on the door..."));
}

TEST_CASE("the Seyan'du's doors: only they and the game open them")
{
    Doorway d(IDR_SEYANDOOR);

    d.c->kindred = KIN_MERCENARY | KIN_MALE;
    CHECK_FALSE(d.use());
    CHECK(d.shut());
    d.c->kindred = KIN_SEYAN_DU | KIN_MALE;
    CHECK(d.use());
    CHECK(d.open());
    d.again();
    CHECK(d.use(Character()));
}

/* ---- the Black Stronghold ---- */

namespace {

/* the tiles of its four coins, in the order of the turn each must have (item_doors.cpp) */
constexpr int coin_tiles[4] = {344487, 343463, 344488, 343464};

/* the four coins: the empty part everywhere but temp at place `odd` */
void lay_coins(int odd, int temp)
{
    for (int n = 0; n < 4; n++) {
        Item coin =
                make_item({.name = "coin", .driver = IDR_BSCOIN, .x = coin_tiles[n] % MAPX, .y = coin_tiles[n] / MAPX});
        coin->temp = n == odd ? temp : IT_BSCOIN_EMPTY;
        CoinData(coin).set_rotation((unsigned)n);
    }
}

Item coin_at(int n)
{
    return Tile(coin_tiles[n]).item();
}

void take_coins()
{
    for (int m : coin_tiles) {
        Tile(m)->it = 0;
    }
}

} // namespace

TEST_CASE(
        "the Stronghold's doors: open when one coin shows the star, or the circle, and three show nothing, all turned "
        "right")
{
    Doorway d;

    for (unsigned key : {(unsigned)DOOR_KEY_STAR, (unsigned)DOOR_KEY_CIRCLE}) {
        const int right = key == DOOR_KEY_STAR ? IT_BSCOIN_STAR : IT_BSCOIN_CIRCLE;
        const int wrong = key == DOOR_KEY_STAR ? IT_BSCOIN_CIRCLE : IT_BSCOIN_STAR;
        INFO("star ", key == DOOR_KEY_STAR);
        DoorData(d.door).set_key(key);
        CHECK(sub_door_driver(d.door) == 0); /* no coins */
        for (int odd = 0; odd < 4; odd++) {
            INFO("at place ", odd);
            lay_coins(odd, right);
            CHECK(sub_door_driver(d.door) == 1);
            for (int n = 0; n < 4; n++) {
                CoinData(coin_at(n)).set_rotation((unsigned)(n + 1) % 4); /* one turned wrong */
                CHECK(sub_door_driver(d.door) == 0);
                CoinData(coin_at(n)).set_rotation((unsigned)n);
                const unsigned it = Tile(coin_tiles[n])->it;
                Tile(coin_tiles[n])->it = 0; /* one missing */
                CHECK(sub_door_driver(d.door) == 0);
                Tile(coin_tiles[n])->it = it;
            }
            coin_at((odd + 1) % 4)->temp = right; /* two of them */
            CHECK(sub_door_driver(d.door) == 0);
            take_coins();
            lay_coins(odd, wrong);
            CHECK(sub_door_driver(d.door) == 0);
            take_coins();
        }
    }
    lay_coins(0, IT_BSCOIN_STAR);
    for (unsigned key : {(unsigned)DOOR_KEY_NEVER, (unsigned)DOOR_KEY_SPECIAL}) {
        DoorData(d.door).set_key(key);
        CHECK(sub_door_driver(d.door) == 0);
    }
}

TEST_CASE("the Stronghold's doors: the coins are the key; without them it is locked like any other")
{
    Doorway d;

    d.lock(DOOR_KEY_STAR);
    CHECK_FALSE(d.use());
    CHECK(has(all_told(d.me.ear), "It's locked"));
    lay_coins(2, IT_BSCOIN_STAR);
    CHECK(d.use());
    CHECK(d.open());
}

TEST_CASE("the Stronghold's coins: each use turns one a quarter, and its picture with it")
{
    BlankWorld w;
    Character c = make_player({});
    Item coin = make_item({.driver = IDR_BSCOIN, .x = X, .y = Y});

    for (int place = 1; place <= 4; place++) {
        game().sprites.add(710 - place, "items/coin." + std::to_string(place)); /* the numbers are in no order */
    }
    coin->sprite[0] = 709;
    for (unsigned turned : {1u, 2u, 3u, 0u, 1u}) {
        coin->flags &= ~IF_UPDATE;
        CHECK(item_kind(IDR_BSCOIN).use(c, coin) == 1);
        CHECK(CoinData(coin).rotation() == turned);
        CHECK(coin->sprite[0] == 709 - (int)turned);
        CHECK(coin.has(IF_UPDATE));
    }
    CHECK(item_kind(IDR_BSCOIN).use(Character(), coin) == 0); /* only by somebody */
    CHECK(CoinData(coin).rotation() == 1);
}

/* ---- levers ---- */

TEST_CASE("levers: they open the door on their tile for its time, and do nothing while it is open or gone")
{
    Doorway d;
    Item lever = make_item({.name = "lever", .driver = IDR_LEVER, .x = X - 3, .y = Y});

    d.lock(KEY);
    d.door->duration = 55;
    LeverData(lever).set_target((unsigned)XY2M(X, Y));
    CHECK(item_kind(IDR_LEVER).use(d.c, lever) == 1);
    CHECK(d.open());
    CHECK(d.door->active == 55);
    CHECK(item_kind(IDR_LEVER).use(d.c, lever) == 0);
    CHECK(d.open());
    d.door->active = 0;
    Tile::at(X, Y)->it = 0;
    CHECK(item_kind(IDR_LEVER).use(d.c, lever) == 0);
}

TEST_CASE("levers: what they switch gives the light it has when it is on")
{
    BlankWorld w;
    Character c = make_player({});
    Item lamp = make_item({.name = "lamp", .flags = IF_USE, .x = X + 3, .y = Y});
    Item lever = make_item({.name = "lever", .driver = IDR_LEVER, .x = X - 3, .y = Y});

    lamp->light[0] = 10;
    lamp->light[1] = 60;
    game().map.add_light(X + 3, Y, 10); /* it glows a little when it is off */
    const int before = Tile::at(X + 3, Y)->light;
    lamp->duration = 9;
    LeverData(lever).set_target((unsigned)XY2M(X + 3, Y));
    CHECK(item_kind(IDR_LEVER).use(c, lever) == 1);
    CHECK(Tile::at(X + 3, Y)->light == before + 50);
}
