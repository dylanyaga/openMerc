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
 * The weather that comes and goes over the zones (game/world/weather.h): the pick by weight, the fade, the end of a
 * spell, a god's weather, the strength a zone has with its own effects, what fills the ground, and the storage.
 */
#include "testutil.h"

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "storage/db/db.h"
#include "storage/db/db_schema.h"
#include "storage/db/zones_db.h"
#include "game/world/weather.h"
#include "app/game.h"
#include "core/server.h"
#include "fixture.h"
#include "net/connection.h"
#include "game/commands/commands.h"
#include "characterize.h"

namespace {

struct TestDb {
    Db db;

    TestDb()
    {
        std::string msg;

        REQUIRE(db.open("test.db", true)); /* not the copied world.db */
        REQUIRE(db_migrate(db, msg));
    }
};

Zone zone_with(int id, Season season, std::vector<WeatherSpell> list)
{
    Zone z;

    z.id = id;
    z.name = "Test";
    z.climate[(size_t)season] = std::move(list);
    return z;
}

} // namespace

TEST_CASE("weather: a zone with no climate has none; one with a climate picks something and fades it in")
{
    std::vector<Zone> zones = {Zone{1, "Bare", {}, {}}, zone_with(2, Season::winter, {{1, 1, 1, {{ZE_SNOW, 60, 60}}}})};
    Weather w;

    for (int s = 0; s < 400; s++) {
        w.advance(zones, Season::winter);
        if (s == 59) { /* 0.5% a second: 30% after a minute */
            CHECK(w.strength(2, ZE_SNOW) == 30);
        }
    }
    CHECK(w.strength(2, ZE_SNOW) == 60); /* it got there and stays */
    CHECK(w.strength(1, ZE_SNOW) == 0);
    CHECK(w.find(1) == nullptr);
    REQUIRE(w.find(2));
    CHECK(w.find(2)->remaining > 0);
}

TEST_CASE("weather: the pick follows the weights, and strengths and hours stay in their ranges")
{
    std::vector<Zone> zones = {zone_with(
            2, Season::autumn,
            {{1, 1, 1, {}}, {3, 2, 5, {{ZE_RAIN, 20, 40}}}, {0, 1, 1, {{ZE_SNOW, 1, 1}}} /* weight 0: never */})};
    Weather w;
    int clear = 0, rain = 0;

    for (int round = 0; round < 2000; round++) {
        w.restore({}); /* no state: the next advance picks */
        w.advance(zones, Season::autumn, (uint64_t)round);
        const Weather::State *st = w.find(2);

        REQUIRE(st);
        if (st->target.empty()) {
            clear++;
            CHECK(st->remaining == Weather::SECONDS_PER_HOUR);
        } else {
            rain++;
            REQUIRE(st->target.count(ZE_RAIN) == 1);
            CHECK(st->target.at(ZE_RAIN) >= 20);
            CHECK(st->target.at(ZE_RAIN) <= 40);
            CHECK(st->remaining >= 2 * Weather::SECONDS_PER_HOUR);
            CHECK(st->remaining <= 5 * Weather::SECONDS_PER_HOUR);
            CHECK(st->target.count(ZE_SNOW) == 0);
        }
    }
    /* clear 1 of 4, rain 3 of 4 */
    CHECK(clear > 400);
    CHECK(clear < 600);
    CHECK(rain + clear == 2000);
}

TEST_CASE("weather: a spell ends after its hours, the next one is picked, the old one fades out")
{
    std::vector<Zone> zones = {zone_with(2, Season::spring, {{1, 1, 1, {{ZE_RAIN, 50, 50}}}})};
    Weather w;

    for (int s = 0; s < 400; s++) {
        w.advance(zones, Season::spring);
    }
    CHECK(w.strength(2, ZE_RAIN) == 50);
    zones[0].climate[(size_t)Season::spring] = {{1, 1, 1, {}}}; /* the next is clear */
    for (int s = 0; s < Weather::SECONDS_PER_HOUR; s++) {
        w.advance(zones, Season::spring);
    }
    CHECK(w.find(2)->target.empty());
    for (int s = 0; s < 120; s++) { /* 0.5% a second: 50 to 0 in 100 s */
        w.advance(zones, Season::spring);
    }
    CHECK(w.strength(2, ZE_RAIN) == 0);
    CHECK(w.find(2)->milli.empty());

    /* a season with nothing to pick from lets everything fade and the zone's state go */
    for (int s = 0; s < 400; s++) {
        w.advance(zones, Season::winter);
    }
    CHECK(w.find(2) == nullptr);
}

TEST_CASE("weather: a god's weather starts now and the version moves with each whole percent")
{
    std::vector<Zone> zones = {zone_with(2, Season::summer, {{1, 1, 1, {}}})};
    Weather w;
    const unsigned v0 = w.version();

    w.start(2, {{ZE_RAIN, 30}, {ZE_CLOUDS, 80}}, 1000);
    CHECK(w.version() != v0);
    CHECK(w.find(2)->remaining == 1000);
    unsigned seen = w.version();
    int moves = 0;

    for (int s = 0; s < 10; s++) {
        w.advance(zones, Season::summer);
        moves += w.version() != seen;
        seen = w.version();
    }
    CHECK(moves == 5); /* 0.5% a second: a new whole percent every second step */
    CHECK(w.strength(2, ZE_RAIN) == 5);
    CHECK(w.strength(2, ZE_CLOUDS) == 5);
    CHECK(w.find(2)->remaining == 990);
}

TEST_CASE("weather: a zone has the stronger of its own effect and the weather's")
{
    BlankWorld w;
    Zone z;

    z.id = 9;
    z.effects = {{ZE_FOG, 60}};
    game().weather.start(9, {{ZE_FOG, 20}, {ZE_RAIN, 40}}, 100);
    for (int s = 0; s < 200; s++) {
        game().weather.advance({z}, Season::winter);
    }
    CHECK(game().weather.strength(9, ZE_FOG) == 0); /* no climate: it faded, the target was cleared at the end */
    game().weather.start(9, {{ZE_FOG, 20}, {ZE_RAIN, 40}}, 100000);
    for (int s = 0; s < 200; s++) {
        game().weather.advance({z}, Season::winter);
    }
    CHECK(game().zone_strength(z, ZE_FOG) == 60);
    CHECK(game().zone_strength(z, ZE_RAIN) == 40);
    CHECK(game().zone_strength(z, ZE_CLOUDS) == 0);
}

TEST_CASE("weather: rain from the weather wets the ground like a zone's own rain")
{
    BlankWorld w;
    Zone z;

    z.id = 9;
    game().weather.start(9, {{ZE_RAIN, 80}}, 100000);
    for (int s = 0; s < 200; s++) {
        game().weather.advance({z}, Season::winter);
    }
    ZoneGround wet{ZE_RAIN, ZE_WET, 10, 150};
    for (int s = 0; s < 20; s++) {
        wet.advance({z}, [](const Zone &zz, int kind) { return game().zone_strength(zz, kind); });
    }
    CHECK(wet.percent(9) > 10);
    ZoneGround plain{ZE_RAIN, ZE_WET, 10, 150};
    for (int s = 0; s < 20; s++) {
        plain.advance({z}); /* the zone's own effects only: dry */
    }
    CHECK(plain.percent(9) == 0);
}

TEST_CASE("weather: the weather is saved with the world and comes back")
{
    BlankWorld w;
    TestDb t;
    Weather a;
    EncodedTable table = weather_table(a);
    std::vector<Change> changes;

    CHECK(table.diff(changes) == 0);
    a.start(2, {{ZE_RAIN, 50}, {ZE_CLOUDS, 70}}, 777);
    a.start(3, {}, 55); /* clear, for a while */
    std::vector<Zone> zones = {zone_with(2, Season::summer, {{1, 1, 1, {}}})};
    for (int s = 0; s < 30; s++) {
        a.advance(zones, Season::summer);
    }
    REQUIRE(table.diff(changes) == 1);
    CHECK(table.diff(changes) == 0);
    {
        Transaction tx(t.db);

        REQUIRE(table.write(t.db, changes.data(), changes.data() + changes.size()));
        REQUIRE(tx.commit());
    }
    Weather b;
    EncodedTable back = weather_table(b);
    size_t rows = 0;

    REQUIRE(back.load_all(t.db, &rows) == 1);
    CHECK(rows == 3); /* two effects of zone 2, the clear zone 3 */
    CHECK(b.state() == a.state());
    CHECK(b.find(3)->remaining == 55);
    CHECK(b.find(2)->milli.at(ZE_RAIN) == 15000);
    CHECK(back.diff(changes) == 0);
}

TEST_CASE("weather: the wind turns and builds slowly, stays in its range, and is told when it moved 5")
{
    std::vector<Zone> zones;
    Weather w;
    Weather::Wind before;
    unsigned version = 0;
    int told = 0, calm = 0;

    for (int s = 0; s < 3000; s++) {
        w.advance(zones, Season::spring, (uint64_t)s);
        const Weather::Wind now = w.wind();

        CHECK(now.direction >= 0);
        CHECK(now.direction < 360);
        CHECK(now.strength >= 0);
        CHECK(now.strength <= 100);
        if (s > 0) {
            const int turn = std::abs((now.direction - before.direction + 540) % 360 - 180);

            CHECK(turn <= 1); /* 0.3 degrees a second, and rounding */
            CHECK(std::abs(now.strength - before.strength) <= 1);
        }
        before = now;
        told += w.wind_version() != version;
        version = w.wind_version();
        calm += now.strength;
    }
    CHECK(told > 10); /* it did not stand still */
    CHECK(told < 600);
    CHECK(calm / 3000 < 40); /* clear sky: a breeze */

    /* the same salts, the same wind */
    Weather a, b;
    for (int s = 0; s < 500; s++) {
        a.advance(zones, Season::winter, (uint64_t)s * 7);
        b.advance(zones, Season::winter, (uint64_t)s * 7);
    }
    CHECK(a.wind() == b.wind());
}

TEST_CASE("weather: the wind is harder under a storm")
{
    std::vector<Zone> zones = {zone_with(2, Season::winter, {{1, 200, 200, {{ZE_CLOUDS, 90, 90}, {ZE_SNOW, 90, 90}}}})};
    Weather stormy;
    long long hard = 0, soft = 0;

    for (int s = 0; s < 3000; s++) {
        stormy.advance(zones, Season::winter, (uint64_t)s);
        hard += s > 500 ? stormy.wind().strength : 0;
    }
    std::vector<Zone> none;
    Weather clear;

    for (int s = 0; s < 3000; s++) {
        clear.advance(none, Season::winter, (uint64_t)s);
        soft += s > 500 ? clear.wind().strength : 0;
    }
    CHECK(hard > soft + 2500 * 10); /* at least 10 points on average */
}

TEST_CASE("weather: #weather as a god sets a zone's weather")
{
    BlankWorld w;
    const int litan = 1352;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    Character c(litan);
    c->flags |= CF_GOD | CF_PLAYER;

    auto said = [&](const char *line) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s", line);
        c->player.say_count = 0;
        capture_stderr([&] { c.command(buf); });
        return ear.text();
    };
    Zone z;
    z.id = 1;
    z.name = "Forest";
    game().zones.list.push_back(z);

    const std::string t = said("weather 1 snow 90");
    INFO(t);
    CHECK(t.find("new weather") != std::string::npos);
    REQUIRE(game().weather.find(1) != nullptr);
    CHECK(game().weather.find(1)->target.at(ZE_SNOW) == 90);

    said("weather 1 fog 30 rain 50");
    CHECK(game().weather.find(1)->target.size() == 2);
    said("weather 1 clear");
    CHECK(game().weather.find(1)->target.empty());
    CHECK(said("weather").find("It is ") != std::string::npos);
    CHECK(said("weather 1 hail 5").find("Unknown weather") != std::string::npos);
}
