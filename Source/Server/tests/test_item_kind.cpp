/*
 * The item kinds (item_kind.h, items.h) and the table mapping the drivers
 * to them (item_kind.cpp).
 */
#include "testutil.h"

#include <string.h>

#include <set>

#include "core/server.h"
#include "game/items/items.h"
#include "app/game.h"

template <typename K> static bool is(int driver)
{
    return dynamic_cast<const K *>(&item_kind(driver)) != nullptr;
}

TEST_CASE("item kind: the kind of each driver")
{
    CHECK(is<DoorKind>(IDR_DOOR));
    CHECK(is<LockpickKind>(IDR_LOCKPICK));
    CHECK(is<TrapKind>(IDR_TRAP));
    CHECK(is<FloorKind>(IDR_TRAP));
    CHECK(is<ArenaGateKind>(IDR_ARENAGATE));
    CHECK(is<FloorPortalKind>(IDR_FLOORPORTAL));
    CHECK(is<BloodPentaKind>(IDR_BLOODPENTA));
    CHECK(is<SpellScrollKind>(IDR_SPELLSCROLL));
    CHECK(is<EyeCollectorKind>(IDR_EYECOLLECTOR));
    CHECK(is<Lab9DoorKind>(IDR_LAB9DOOR));
    CHECK(is<SoulstoneKind>(IDR_SOULSTONE));
    CHECK(is<CampfireKind>(IDR_CAMPFIRE));
    /* the Seyan'du door is a door that only the Seyan'du open */
    CHECK(is<SeyanDoorKind>(IDR_SEYANDOOR));
    CHECK(is<DoorKind>(IDR_SEYANDOOR));
    CHECK(!is<SeyanDoorKind>(IDR_DOOR));
}

TEST_CASE("item kind: drivers that behave the same share one kind")
{
    CHECK(&item_kind(IDR_INVISDOOR) == &item_kind(IDR_DOOR));
    CHECK(&item_kind(IDR_PERSONALCHEST) == &item_kind(IDR_CREATEITEM));
    CHECK(&item_kind(IDR_ATTACKTRIGGER) == &item_kind(IDR_CREATEITEM));
    for (int nr : {IDR_NONE, IDR_HOLYWATER, IDR_SEYANSWORD, IDR_SPIDERWEB, IDR_PERSONAL, IDR_GREENBALL}) {
        INFO("driver ", nr);
        CHECK(&item_kind(nr) == &item_kind(IDR_HOLYWATER));
        CHECK(typeid(item_kind(nr)) == typeid(InertKind));
    }

    std::set<const ItemKind *> kinds;
    for (int nr = 0; nr < IDR_COUNT; nr++) {
        kinds.insert(&item_kind(nr));
    }
    /* 71 drivers: 59 kinds of their own, one for the 3 creating drivers,
       one for the 2 doors, one for the 6 inert ones (driver 0: decoration
       such as the table with vase), the unknown one for IDR_ICE */
    CHECK(kinds.size() == 63);
}

TEST_CASE("item kind: unknown drivers have the kind that knows nothing")
{
    const ItemKind &unknown = item_kind(-1);

    for (int nr : {(int)IDR_ICE, (int)IDR_COUNT, 1000}) {
        INFO("driver ", nr);
        CHECK(&item_kind(nr) == &unknown);
    }
    CHECK(!is<InertKind>(-1));
}

TEST_CASE("item kind: what a kind doesn't override logs the unknown driver")
{
    OpenWorld w;
    int in = 0;

    for (int n = 1; n < MAXITEM && !in; n++) {
        if (world.items[n].used != USE_EMPTY && world.items[n].driver == IDR_NONE) {
            in = n;
        }
    }
    REQUIRE(in);
    Item it(in);
    Character none;
    const ItemKind &unknown = item_kind(-1);
    std::string id = " (" + std::to_string(in) + ")";
    std::string name = std::string(" for item ") + world.items[in].name + id;
    {
        LogTo log("kind.log");

        CHECK(unknown.use(none, it) == 0);
        CHECK(unknown.step(none, it) == 0);
        unknown.step_off(none, it);
        unknown.expire(it);
        unknown.look(none, it);
        /* known kinds: only what they lack */
        CHECK(item_kind(IDR_FLOORPORTAL).use(none, it) == 0); /* only stepped on */
        item_kind(IDR_FLOORPORTAL).step_off(none, it);        /* silent */
        CHECK(item_kind(IDR_TRAP).use(none, it) == 0);        /* silent */
        item_kind(IDR_DOOR).step_off(none, it);               /* never stepped on */
        item_kind(IDR_DOOR).look(none, it);
    }
    std::string text = read_file("kind.log");
    auto count = [&](const std::string &s) {
        size_t n = 0;
        for (size_t p = text.find(s); p != std::string::npos; p = text.find(s, p + 1)) {
            n++;
        }
        return n;
    };
    CHECK(count("use_driver (use_driver.c): Unknown use_driver 0 for item " + std::to_string(in)) == 2);
    CHECK(count("unknown step driver 0" + name) == 3);
    CHECK(count("unknown expire driver 0" + name) == 1);
    CHECK(count("Unknown look_driver 0") == 2);
}

TEST_CASE("item kind: every item template that is used through its driver has one")
{
    OpenWorld w;
    std::set<int> missing;

    for (int n = 1; n < MAXTITEM; n++) {
        if (world.item_templates[n].used == USE_EMPTY || !(world.item_templates[n].flags & IF_USESPECIAL)) {
            continue;
        }
        int d = world.item_templates[n].driver;
        if (&item_kind(d) == &item_kind(-1) || is<FloorPortalKind>(d)) {
            missing.insert(d);
        }
    }
    /* the world data's known gap (legacy, as in the old switch): a floor
	   portal (62, only stepped on) marked IF_USESPECIAL; using it logs
	   "Unknown use_driver" and does nothing. (Driver 0 items such as the
	   table with vase are decoration: inert.) A new gap fails here. */
    CHECK(missing == std::set<int>{IDR_FLOORPORTAL});
}

TEST_CASE("item kind: a ring part with money in the hand works as with an empty hand")
{
    OpenWorld w;
    game().item_pool.init();
    const int pl = 1344; /* Litan */
    Character c(pl);
    const unsigned int money = 0x80000000u | 1234;

    /* a golden ring wants a gem: money is none, so nothing happens and the money stays */
    Item ring = Item::create(337);
    REQUIRE(ring);
    ring->carried = pl;
    c->citem = money;
    CHECK(item_kind(IDR_RINGPART).use(c, ring) == 0);
    CHECK(v(c->citem) == money);
    CHECK(ring.used());

    /* a piece of gold becomes a golden ring with nothing in the hand: the money stays in it */
    Item piece = Item::create(360);
    REQUIRE(piece);
    piece->carried = pl;
    c->item[0] = piece.nr();
    CHECK(item_kind(IDR_RINGPART).use(c, piece) == 1);
    CHECK(v(c->citem) == money);
    CHECK_FALSE(piece.used());
    bool got_ring = false;
    for (int n = 0; n < 40; n++) {
        if (c->item[n] && Item((int)c->item[n])->temp == 337) {
            got_ring = true;
        }
    }
    CHECK(got_ring);
}

TEST_CASE("item kind: a kind that needs a user, used by no one, does nothing to anyone")
{
    OpenWorld w;
    game().item_pool.init();

    int users = 0;
    for (int driver = 0; driver < 256; driver++) {
        if (!is<UserKind>(driver)) {
            continue;
        }
        users++;
        Item it = Item::create(IT_BLANK);
        REQUIRE(it);
        it->driver = driver;
        struct character before = world.chars[0];

        int ret = item_kind(driver).use(Character(), it);

        bool answers_one = driver == IDR_TELEPORT || driver == IDR_TELEPORTSCROLL || driver == IDR_TELEPORT3;
        INFO("driver ", driver);
        CHECK(ret == (answers_one ? 1 : 0));
        CHECK(memcmp(&before, &world.chars[0], sizeof(before)) == 0); /* record 0 untouched */
        it->used = USE_EMPTY;
    }
    CHECK(users >= 36);
}

TEST_CASE("item kind: a candle lights when used and goes out on its timer")
{
    OpenWorld w;
    game().item_pool.init();

    const int dorun = 1;
    for (int temp : {1130, 1149}) { /* Candle, Candle Group 2 */
        INFO("template ", temp);
        REQUIRE(world.item_templates[temp].driver == IDR_CANDLE);
        Item candle = Item::create(temp);
        REQUIRE(candle);
        candle->carried = dorun;
        REQUIRE(!candle->active);
        {
            LogTo log("candle.log");
            candle.use(Character(dorun), true);
        }
        CHECK(v(candle->active) == v(candle->duration)); /* lit: the template's light and lit sprite count */
        CHECK(v(candle->duration) > 0);
        CHECK(read_file("candle.log").find("Unknown use_driver") == std::string::npos);
        candle->used = USE_EMPTY;
    }
}

TEST_CASE("item kind: the table with vase is decoration: using it does nothing, silently")
{
    OpenWorld w;
    game().item_pool.init();

    REQUIRE(world.item_templates[1057].driver == IDR_NONE);
    bool highlighted = world.item_templates[1057].flags & IF_USESPECIAL; /* under the mouse */
    REQUIRE(highlighted);
    Item table = Item::create(1057);
    REQUIRE(table);
    std::string text;
    {
        LogTo log("table.log");
        CHECK(item_kind(table->driver).use(Character(1), table) == 0);
        text = read_file(log.file);
    }
    CHECK(text.find("Unknown use_driver") == std::string::npos);
    CHECK(!table->active);
    table->used = USE_EMPTY;
}
