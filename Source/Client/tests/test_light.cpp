/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The light over the view: the forms of the pictures (game/art_forms), the sun and the lamps and who throws a shadow
   from which (game/light_scene), and who is seen in a mirror (game/mirror). */
#include "doctest.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "core/compat.h"
#include "game_scene.h"
#include "known_sprites.h"
#include "Common/char_motion.h"
#include "Common/daylight.h"
#include "Common/spell_visuals.h"
#include "Common/tile_flags.h"
#include "game/draw_list.h"
#include "game/mirror.h"
#include "gfx/fx_bits.h"

namespace {

enum : int {
    FLOOR = 500,
    WALL = 900, /* 44 pixels high */
    WINDOW = 902,
    DOOR = 904, /* and 905, the open one */
    LAMP = 910,
    CARPET = 911,
    PERSON = 5000
};

struct ShapeRenderer : NullRenderer {
    SpriteShape shape(int nr) override
    {
        if (nr == CARPET) {
            return {0, 26, 31, 31, 32};
        }
        return {0, 4, 31, 63, 64};
    }
};

/* a room or a field of the test's own, at midnight without a moon */
struct Lit : GameScene {
    ShapeRenderer shapes;
    ArtForms forms;
    DrawList list;
    LightScene &lights = client().world.lights;

    Lit()
    {
        for (const int with_low : {0, 1}) {
            forms.set(WALL + with_low, {.form = ArtForm::Wall});
            forms.set(WINDOW + with_low, {.form = ArtForm::Window});
        }
        forms.set(DOOR, {.form = ArtForm::DoorX});
        forms.set(LAMP, {.flame = 10});
        for (int n = 0; n < TILEX * TILEY; n++) {
            tiles[n].ba_sprite = FLOOR;
            tiles[n].light = tiles[n].lamp = 15;
        }
        lights.time = 0;
        lights.moon = 0;
    }
    /* what a tick and a frame do */
    void go()
    {
        lights.update(client().world.map, client().world.clouds, forms, shapes);
        lights.place(list, 0, 0, forms, shapes);
    }
    void lamp(int x, int y, int strength = 120)
    {
        tile(x, y).it_sprite = tile(x, y).obj1 = LAMP;
        tile(x, y).it_light = (unsigned char)strength;
    }
    DrawItem &stand(int x, int y, int ch = 7, int nr = PERSON)
    {
        DrawItem it;

        it.x = x, it.y = y, it.ch = ch, it.nr = nr;
        it.casts = nr;
        it.effect = (int)FX_LIGHTED;
        tile(x, y).ch_nr = (unsigned short)ch;
        tile(x, y).obj2 = nr;
        list.items.push_back(it);
        return list.items.back();
    }
    std::multiset<int> shadows() const
    {
        std::multiset<int> from;

        for (const CastShadow &s : list.shadows) {
            from.insert(s.source);
        }
        return from;
    }
    /* what the renderer is told of a tile: 0 the light from everywhere, 1 its height, 2 the sun, 3 what it is */
    int told(int x, int y, int what) const
    {
        return lights.light().tiles[(x + y * TILEX) * 4 + what];
    }
};

} // namespace

TEST_CASE("sky: the sun rises in the east, stands in the south and sets in the west; at night there is the moon")
{
    const SkyLight morning = sky_light(7.5f, 5), noon = sky_light(14.5f, 5), evening = sky_light(21.5f, 5);

    /* x grows to the south, y to the east */
    CHECK(morning.y > 0.8f);
    CHECK(noon.x > 0.99f);
    CHECK(evening.y < -0.8f);
    CHECK(noon.slope > 2 * morning.slope);
    CHECK(noon.strength == 255);
    CHECK_FALSE(noon.moon);
    const SkyLight night = sky_light(1, 9);
    CHECK(night.moon);
    CHECK(night.strength == 9);
    CHECK(sky_light(1, 0).strength == 0);
    for (int minute = 0; minute < 24 * 60; minute++) {
        const SkyLight s = sky_light((float)minute / 60, 14);

        CHECK(std::hypot(s.x, s.y) == doctest::Approx(1));
        CHECK(s.slope > 0.1f);
    }
}

TEST_CASE("art forms: what the file says of a picture, of a door only its shut one, and a thing where it says nothing")
{
    Lit s;

    CHECK(s.forms.form(WALL) == ArtForm::Wall);
    CHECK(s.forms.form(WALL + 1) == ArtForm::Wall);
    CHECK(s.forms.form(DOOR) == ArtForm::DoorX);
    CHECK(s.forms.form(DOOR + 1) == ArtForm::Thing);
    for (int nr : {-1, 0, 1, 5000, 1000000}) {
        CHECK(s.forms.form(nr) == ArtForm::Thing);
        CHECK(s.forms.caster(nr).fence == 0);
    }
    CHECK(s.forms.box(WALL, s.shapes.shape(WALL)) == 44);
    CHECK(s.forms.box(WINDOW, s.shapes.shape(WINDOW)) == 44);
    CHECK(s.forms.box(LAMP, s.shapes.shape(LAMP)) == 0);
    CHECK(s.forms.flame(LAMP, s.shapes.shape(LAMP)) == 10);
    CHECK(s.forms.flame(PERSON, s.shapes.shape(PERSON)) == 33); /* its middle */

    s.forms.set(40, {ArtForm::FenceNE, -1, 3, -2});
    CHECK(s.forms.caster(40).fence == (FENCE_NORTH | FENCE_EAST));
    CHECK(s.forms.caster(40).stand_x == 3);
    CHECK(s.forms.caster(40).stand_y == -2);
    CHECK(s.forms.form(41) == ArtForm::Thing);
}

TEST_CASE("light: a character throws a shadow from every lamp he can be seen from, not from one behind a wall")
{
    Lit s;

    s.lamp(20, 20);
    s.lamp(24, 24);
    s.stand(20, 24);
    s.go();
    CHECK(s.lights.light().count == 2);
    CHECK(s.shadows() == std::multiset<int>{0, 1});
    s.tile(20, 22).fg_sprite = WALL; /* between him and the first */
    s.go();
    CHECK(s.shadows() == std::multiset<int>{1});
    s.tile(20, 22).fg_sprite = 0;
    s.tile(20, 22).it_sprite = s.tile(20, 22).obj1 = DOOR; /* shut */
    s.go();
    CHECK(s.shadows() == std::multiset<int>{1});
    s.tile(20, 22).it_sprite = s.tile(20, 22).obj1 = DOOR + 1; /* open */
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0, 1});
}

TEST_CASE("light: a shadow goes up the walls behind who throws it, on the sides that are seen")
{
    Lit s;
    auto walls = [&] {
        std::vector<std::string> on;

        for (const WallShadow &w : s.list.on_walls) {
            on.push_back(std::to_string(w.wall_x) + "," + std::to_string(w.wall_y) + (w.to_x ? " x" : " y"));
        }
        return on;
    };
    auto has = [&](const char *what) {
        const std::vector<std::string> on = walls();

        return std::find(on.begin(), on.end(), what) != on.end();
    };

    s.lamp(20, 20);
    s.stand(20, 23);
    s.go();
    CHECK(walls().empty());
    for (int x = 15; x <= 25; x++) { /* a wall behind him, and one behind that */
        s.tile(x, 25).fg_sprite = WALL;
        s.tile(x, 27).fg_sprite = WALL;
    }
    s.go();
    CHECK(has("20,25 y"));
    CHECK_FALSE(has("20,25 x")); /* (the next piece of the wall is there) */
    CHECK_FALSE(has("20,27 y"));
    CHECK_FALSE(has("15,25 y")); /* far beside him */
    CHECK(std::is_sorted(s.list.on_walls.begin(), s.list.on_walls.end(),
                         [](const WallShadow &a, const WallShadow &b) { return a.wall_x < b.wall_x; }));

    /* the other side of a wall that is seen: from a lamp further along x */
    s.lamp(30, 40);
    s.stand(27, 40, 8);
    s.tile(25, 40).fg_sprite = WALL;
    s.go();
    CHECK(has("25,40 x"));
    CHECK_FALSE(has("25,40 y"));
    /* a wall behind the lamp's own side has none: the light comes from there */
    s.tile(20, 18).fg_sprite = WALL;
    s.go();
    CHECK_FALSE(has("20,18 y"));
    CHECK_FALSE(has("20,18 x"));
}

TEST_CASE("light: a shadow on a wall that the light only grazes has no gap, but goes into no opening")
{
    const auto on_wall = [](int lamp_x, int lamp_y, int y, bool along_x, int opening) {
        Lit s;
        std::vector<int> on;

        s.lamp(along_x ? lamp_x : lamp_y, along_x ? lamp_y : 40 - lamp_x, 200);
        s.stand(along_x ? 18 : y, along_x ? y : 22);
        for (int n = 12; n <= 32; n++) {
            if (n != opening) {
                s.tile(along_x ? n : 17, along_x ? 27 : 40 - n).fg_sprite = WALL;
            }
        }
        s.go();
        for (const WallShadow &w : s.list.on_walls) {
            on.push_back(along_x ? w.wall_x : 40 - w.wall_y);
        }
        std::sort(on.begin(), on.end());
        return on;
    };

    for (const int lamp_x : {10, 13, 16}) {
        for (int lamp_y = 22; lamp_y <= 26; lamp_y++) {
            CAPTURE(lamp_x);
            CAPTURE(lamp_y);
            const std::vector<int> on = on_wall(lamp_x, lamp_y, 26, true, 0);

            REQUIRE_FALSE(on.empty());
            CHECK(on.back() - on.front() == (int)on.size() - 1);
        }
    }
    CHECK(on_wall(13, 24, 26, true, 0) == std::vector<int>{18, 19, 20, 21, 22, 23});
    CHECK(on_wall(13, 24, 26, true, 21) == std::vector<int>{18, 19, 20, 22, 23});
    /* a wall that runs along y: its other side is seen */
    const std::vector<int> other = on_wall(13, 20, 18, false, 0);
    REQUIRE(other.size() > 2);
    CHECK(other.back() - other.front() == (int)other.size() - 1);
}

TEST_CASE("light: what is a wall goes by its picture, so a fake one is not given away")
{
    Lit s;

    s.tile(20, 20).fg_sprite = WALL; /* one can walk and see through it, no flag says it is one */
    s.tile(21, 20).fg_sprite = WALL;
    s.tile(21, 20).flags = ISWALL;
    s.tile(22, 20).flags = ISWALL; /* and nothing is there */
    s.tile(23, 20).fg_sprite = WINDOW;
    s.go();
    CHECK(s.told(20, 20, 1) > 60);
    CHECK(s.told(20, 20, 1) == s.told(21, 20, 1));
    CHECK(s.told(22, 20, 1) == 0);
    CHECK(s.told(20, 20, 3) == 0);
    CHECK(s.told(23, 20, 3) == (TILE_WINDOW | TILE_HOLE));
}

TEST_CASE("light: who stands before the window of a lit room throws a shadow, before its wall none")
{
    Lit s;

    s.lamp(20, 24);
    for (int x = 10; x <= 30; x++) {
        s.tile(x, 21).fg_sprite = WALL;
    }
    s.stand(20, 19);
    s.go();
    CHECK(s.shadows().empty());
    s.tile(20, 21).fg_sprite = WINDOW;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
}

TEST_CASE("light: what can be seen through, lies flat or must have none throws no shadow")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24).alpha = 100;
    s.stand(21, 24, 8).casts = 0;
    s.stand(22, 24, 9, CARPET);
    s.stand(23, 24, 10, WALL); /* (the light map has its shadow) */
    s.go();
    CHECK(s.shadows().empty());
    s.stand(24, 24, 11).alpha = 255;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
}

TEST_CASE("light: what Hide has lowered throws the shadow of its full picture")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24, 0, CARPET).casts = PERSON;
    s.go();
    REQUIRE(s.shadows() == std::multiset<int>{0});
    CHECK(s.list.shadows[0].thing.nr == PERSON);
}

TEST_CASE("light: the sun throws shadows in the open only, and a lamp there hardly shows where it shines")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24);
    s.go();
    CHECK(s.lights.light().sources[0].strength == 120);
    s.lights.time = 14 * SKY_HOUR;
    s.go();
    CHECK(s.shadows().count(-1) == 1);
    CHECK(s.lights.light().sources[0].strength == 120);
    CHECK(s.lights.light().sources[0].in_sun == doctest::Approx(LAMP_BY_DAY));
    s.tile(20, 24).flags = s.tile(20, 20).flags = ROOFED;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    CHECK(s.lights.light().sources[0].in_sun == 1);
    CHECK((s.told(20, 24, 3) & TILE_ROOF) != 0);
}

TEST_CASE("light: what somebody carries hardly shows where the sun shines either, and has all of its light in a room")
{
    Lit s;
    auto carried = [&] {
        s.go();
        REQUIRE(s.lights.light().count == 1);
        CHECK(s.lights.light().sources[0].strength == 44);
        return s.lights.light().sources[0].in_sun;
    };

    s.stand(20, 24, 7);
    s.tile(20, 24).obj2 = PERSON;
    s.tile(20, 24).ch_light = 44;
    CHECK(carried() == doctest::Approx(LAMP_BY_DAY));
    s.tile(20, 24).flags = ROOFED;
    CHECK(carried() == 1);
}

TEST_CASE("light: a lamp nobody knows of still lights the place as the server says, one that is known is not counted "
          "twice")
{
    Lit s;

    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].lamp = 5; /* 24 of 64 */
        s.tiles[n].flags = ROOFED;
        s.tiles[n].light = 5;
    }
    s.go();
    CHECK(s.told(20, 20, 0) == doctest::Approx(255 * 24 / 64).epsilon(0.03));
    s.lamp(20, 20, 250);
    s.go();
    CHECK(s.told(20, 20, 0) == 0); /* all of it comes from the lamp now */
    CHECK(s.told(45, 45, 0) == doctest::Approx(255 * 24 / 64).epsilon(0.03));
}

TEST_CASE("light: the picture of the still lights is made again only when something in it has changed")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24);
    s.go();
    const unsigned first = s.lights.light().version;
    CHECK(first != 0);
    s.tile(20, 24).ch_light = 40; /* that moves */
    s.lights.time += 1;
    s.go();
    CHECK(s.lights.light().version == first);
    s.tile(20, 20).it_light = 0; /* it goes out */
    s.go();
    const unsigned out = s.lights.light().version;
    CHECK(out != first);
    s.tile(25, 25).fg_sprite = WALL;
    s.go();
    CHECK(s.lights.light().version != out);
}

TEST_CASE("light: after every change the tiles are told as they would be of a place that was never seen before")
{
    Lit s;
    const auto told = [](const LightScene &l) {
        return std::vector<unsigned char>(l.light().tiles, l.light().tiles + TILEX * TILEY * 4);
    };
    std::vector<unsigned char> before = told(s.lights);
    /* tells whether the light from everywhere is another one behind the place where the walls are put */
    const auto changed = [&] {
        LightScene fresh;

        fresh.time = s.lights.time, fresh.moon = s.lights.moon;
        fresh.update(client().world.map, client().world.clouds, s.forms, s.shapes);
        s.lights.update(client().world.map, client().world.clouds, s.forms, s.shapes);
        const std::vector<unsigned char> now = told(s.lights);
        const size_t behind = (20 + 15 * TILEX) * 4;
        const bool other = now[behind] != before[behind];

        CHECK(now == told(fresh));
        CHECK(s.lights.light().count == fresh.light().count);
        before = now;
        return other;
    };

    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].lamp = 4;
    }
    CHECK(changed());
    s.lamp(15, 15);
    CHECK(changed());
    CHECK_FALSE(changed());
    s.tile(17, 15).fg_sprite = WALL;
    CHECK(changed()); /* only what is between them is another */
    CHECK_FALSE(changed());
    s.tile(17, 15).fg_sprite = WINDOW;
    CHECK(changed());
    s.tile(17, 15).fg_sprite = 0;
    s.tile(17, 15).it_sprite = s.tile(17, 15).obj1 = DOOR;
    CHECK(changed());
    s.tile(17, 15).it_sprite = DOOR + 1; /* it is opened */
    CHECK(changed());
    s.tile(20, 17).ch_light = 30, s.tile(20, 17).obj2 = PERSON;
    CHECK(changed());
    s.tile(20, 17).ch_light = 0;
    s.tile(20, 18).ch_light = 30, s.tile(20, 18).obj2 = PERSON;
    CHECK(changed());
    s.tile(20, 18).ch_light = 0;
    CHECK(changed());
    s.tile(15, 15).it_light = 60;
    CHECK(changed());
    std::rotate(s.tiles, s.tiles + 1, s.tiles + TILEX * TILEY); /* he goes a step */
    CHECK(changed());
    s.tile(14, 15).it_light = 0;
    CHECK(changed());
}

TEST_CASE("light: who carries a light has it where he is drawn, and no shadow from it; others have")
{
    Lit s;

    s.tile(20, 24).ch_light = 60;
    DrawItem &me = s.stand(20, 24, 7);
    me.xoff = 16, me.yoff = 8; /* a whole tile along x, on his way */
    s.go();
    const WorldLight l = s.lights.light();
    REQUIRE(l.count == 1);
    CHECK(l.still == 0);
    CHECK(l.sources[0].x == doctest::Approx(21.5));
    CHECK(l.sources[0].y == doctest::Approx(24.5));
    CHECK(s.shadows().empty());
    s.stand(24, 24, 8);
    s.go();
    REQUIRE(s.list.shadows.size() == 1);
    CHECK(s.list.shadows[0].x == 24);

    s.list.items[0].casts = 0; /* also who throws no shadow himself, a ghost say */
    s.list.items[0].xoff = 8, s.list.items[0].yoff = 4;
    s.go();
    CHECK(s.lights.light().sources[0].x == doctest::Approx(21));
}

TEST_CASE("light: a spell shines in its colour while it runs, on all but who has it")
{
    Lit s;
    DrawItem spell;

    s.stand(20, 24, 7);
    s.stand(22, 24, 8);
    spell.kind = DrawItem::Spell;
    spell.x = 20, spell.y = 24, spell.ch = 7;
    spell.spell = SPELL_VISUAL_BLESS;
    spell.age16 = 16 * 12;
    s.list.items.push_back(spell);
    spell.front = true; /* (the same one's other half) */
    s.list.items.push_back(spell);
    s.go();
    REQUIRE(s.lights.light().count == 1);
    CHECK(s.lights.light().sources[0].strength > 10);
    CHECK(s.lights.light().sources[0].colour != 0);
    auto own = [&](int k) {
        return (unsigned)s.list.items[(size_t)k].effect >> FX_OWN_LIGHT_AT & FX_OWN_LIGHT;
    };
    CHECK(own(0) == 1);
    CHECK(own(1) == 0);
    REQUIRE(s.list.shadows.size() == 1); /* of the other one */
    CHECK(s.list.shadows[0].x == 22);
    for (DrawItem &it : s.list.items) {
        it.age16 = 16 * 36; /* it is over */
    }
    s.go();
    CHECK(s.lights.light().count == 0);
    CHECK(s.shadows().empty());
}

TEST_CASE(
        "light: of more lamps than there is room for the strongest are left, and some room is kept for what is carried")
{
    Lit s;
    constexpr int most = LIGHTS_MOST - 12;

    for (int n = 0; n < most + 10; n++) {
        s.lamp(2 + n % 40, 2 + n / 40 * 3, 60 + n);
    }
    for (int x = 2; x < 32; x++) {
        s.stand(x, 40, 100 + x);
        s.tile(x, 40).ch_light = 30;
    }
    s.go();
    const WorldLight l = s.lights.light();
    REQUIRE(l.still == most);
    CHECK(l.count == LIGHTS_MOST - 1);
    CHECK(std::all_of(l.sources, l.sources + most, [](const LightSource &a) { return a.strength >= 60 + 10; }));
}

TEST_CASE("light: a lamp's light is where its flame is, over its foot, and in a room under the roof")
{
    Lit s;
    auto source = [&] {
        s.go();
        REQUIRE(s.lights.light().count == 1);
        return s.lights.light().sources[0];
    };
    auto stands = [&](int x, int y, int flame) {
        s.forms.set(LAMP, {.flame = flame, .stand_x = x, .stand_y = y});
    };

    s.lamp(20, 30);
    const float high = source().height; /* 46 pixels over where it stands */
    CHECK(high == doctest::Approx(46 / 19.6));
    CHECK(source().x == 20.5f);
    CHECK(source().y == 30.5f);
    CHECK(source().colour == 0xFFD9A0);
    s.tile(20, 30).it_light_colour = 0x4060FF;
    CHECK(source().colour == 0x4060FF);
    s.tile(20, 30).it_y = 20; /* drawn lower, on a table that is not there */
    CHECK(source().height == doctest::Approx(26 / 19.6));
    s.tile(20, 30).it_y = 60;
    CHECK(source().height == doctest::Approx(0.3));
    s.tile(20, 30).it_y = 0;
    s.tile(20, 30).flags = ROOFED;
    CHECK(source().height < high);
    CHECK(source().height > 2);
    s.tile(20, 30).flags = 0;

    stands(8, 0, 10); /* to the right on the canvas is further along both ways of the map */
    CHECK(source().x == doctest::Approx(20.75));
    CHECK(source().y == doctest::Approx(30.75));
    stands(0, 4, 10); /* and down is back along y */
    CHECK(source().x == doctest::Approx(20.75));
    CHECK(source().y == doctest::Approx(30.25));
    CHECK(source().height == doctest::Approx(50 / 19.6));
    stands(30, 0, 10); /* it stays in its tile */
    CHECK(source().x == doctest::Approx(20.85));
    CHECK(source().y == doctest::Approx(30.85));
    stands(0, 0, -1); /* nobody said where: the middle of the picture */
    CHECK(source().height == doctest::Approx(23 / 19.6));
}

TEST_CASE("light: a room nobody sees into is as a wall, open ground that is not seen is not")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24);
    s.tile(20, 22).ba_sprite = 0;
    s.go();
    CHECK(s.told(20, 22, 1) == 0);
    CHECK((s.told(20, 22, 3) & TILE_HIDDEN) == 0);
    CHECK(s.shadows() == std::multiset<int>{0});
    s.tile(20, 22).flags = ROOFED;
    s.go();
    CHECK(s.told(20, 22, 1) > 60);
    CHECK((s.told(20, 22, 3) & TILE_HIDDEN) != 0);
    CHECK(s.shadows().empty());
}

TEST_CASE("light: a cloud takes the sun away and gives a part of it back from everywhere")
{
    Lit s;
    std::array<unsigned char, ZE_KINDS> strength = {};

    s.lights.time = 14 * SKY_HOUR;
    s.go();
    CHECK(s.told(20, 20, 2) == 255);
    const int clear = s.told(20, 20, 0);
    CHECK(clear == doctest::Approx(255 * 0.14).epsilon(0.03));
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].zone = 1;
    }
    strength[ZE_CLOUDS] = 100;
    client().world.zones.set(1, strength);
    client().world.clouds.update(client().world.map, client().world.zones);
    s.go();
    CHECK(s.told(20, 20, 2) == doctest::Approx(25).epsilon(0.05));
    CHECK(s.told(20, 20, 0) == doctest::Approx(255 * (0.14 + 0.45)).epsilon(0.02));
}

TEST_CASE("light: in a room the day gives less than the server says, without the sun; outside a lamp nobody knows of "
          "hardly shows by day")
{
    Lit s;

    s.lights.time = 14 * SKY_HOUR;
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].light = 0; /* 64 of 64 */
        s.tiles[n].flags = n % TILEX < 28 ? ROOFED : 0;
    }
    s.go();
    CHECK(s.told(15, 20, 0) == doctest::Approx(255 * 0.45).epsilon(0.02));
    const int outside = s.told(40, 20, 0);
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].light = 5; /* 24 */
        s.tiles[n].lamp = 5;
    }
    s.go();
    CHECK(s.told(15, 20, 0) == doctest::Approx(255 * 24 / 64).epsilon(0.02));
    CHECK(s.told(40, 20, 0) - outside == doctest::Approx(255 * 24 / 64 * 0.15).epsilon(0.1));
}

TEST_CASE("light: from tile to tile it changes in smooth steps, but not through the edge of a roof, and a wall's top "
          "is as "
          "light as the open ground beside it")
{
    Lit s;

    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].flags = ROOFED;
        s.tiles[n].lamp = n % TILEX < 20 ? 5 : 15;
    }
    s.go();
    const int full = s.told(15, 20, 0);
    CHECK(full == doctest::Approx(255 * 24 / 64).epsilon(0.02));
    CHECK(s.told(18, 20, 0) == full);
    CHECK(s.told(19, 20, 0) == doctest::Approx(full * 3 / 4).epsilon(0.03));
    CHECK(s.told(20, 20, 0) == doctest::Approx(full / 4).epsilon(0.05));
    CHECK(s.told(21, 20, 0) == 0);
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].flags = n % TILEX < 20 ? 0 : ROOFED;
    }
    s.go();
    CHECK(s.told(19, 20, 0) == full);
    CHECK(s.told(20, 20, 0) == 0);
    s.tile(20, 20).fg_sprite = WALL; /* the open ground on one side, the dark room on the other */
    s.go();
    CHECK(s.told(20, 20, 0) == full);
    s.tile(25, 20).fg_sprite = WALL;
    s.go();
    CHECK(s.told(25, 20, 0) == 0);
}

TEST_CASE("light: what is hardly any of the light at a place throws no shadow there")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 28);
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    for (int n = 0; n < TILEX * TILEY; n++) {
        s.tiles[n].lamp = 0; /* as light as can be */
    }
    s.go();
    CHECK(s.shadows().empty());
    s.list.items[0].y = 22; /* close to it */
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
}

TEST_CASE("light: of many lamps the four that give the most throw the shadows")
{
    Lit s;

    for (int n = 0; n < 6; n++) {
        s.lamp(20, 20 + 2 * n);
    }
    s.stand(23, 25);
    s.go();
    CHECK(s.shadows() == std::multiset<int>{1, 2, 3, 4});
}

TEST_CASE("light: what stays keeps its shadows until a lamp or a wall changes")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24, 0);
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    s.tile(20, 22).fg_sprite = WALL;
    s.go();
    CHECK(s.shadows().empty());
    s.tile(20, 22).fg_sprite = 0;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    s.tile(20, 20).it_light = 0;
    s.go();
    CHECK(s.shadows().empty());
}

TEST_CASE("light: a fence throws a shadow, the way it runs; a wall and a door have theirs in the light map")
{
    enum : int {
        FENCE = 920
    };
    struct Way {
        ArtForm form;
        int runs;
    };
    for (const Way &w :
         {Way{ArtForm::FenceX, FENCE_NORTH | FENCE_SOUTH}, Way{ArtForm::FenceY, FENCE_WEST | FENCE_EAST},
          Way{ArtForm::FenceNW, FENCE_NORTH | FENCE_WEST}, Way{ArtForm::FenceNE, FENCE_NORTH | FENCE_EAST},
          Way{ArtForm::FenceSW, FENCE_SOUTH | FENCE_WEST}, Way{ArtForm::FenceSE, FENCE_SOUTH | FENCE_EAST}}) {
        Lit s;

        s.forms.set(FENCE, {.form = w.form});
        s.forms.set(DOOR, {.form = ArtForm::DoorY});
        s.lamp(20, 20);
        s.stand(20, 24, 0, FENCE);
        s.stand(24, 24, 0, DOOR);
        s.go();
        REQUIRE(s.list.shadows.size() == 1);
        CHECK(s.list.shadows[0].thing.fence == w.runs);
        CHECK(s.list.shadows[0].x == 20);
    }
}

TEST_CASE("light: a spell shines less where the sun does, and its light is under the roof of a room")
{
    Lit s;
    DrawItem spell;
    auto shines = [&] {
        s.go();
        REQUIRE(s.lights.light().count == 1);
        return s.lights.light().sources[0];
    };

    s.stand(20, 24, 7);
    spell.kind = DrawItem::Spell;
    spell.x = 20, spell.y = 24, spell.ch = 7;
    spell.age16 = 16 * 12;
    spell.spell = SPELL_VISUAL_BLESS;
    s.list.items.push_back(spell);
    CHECK(shines().in_sun == doctest::Approx(0.4));
    s.tile(20, 24).flags = ROOFED;
    CHECK(shines().in_sun == 1);
    for (int kind = SPELL_VISUAL_NONE + 1; kind <= SPELL_VISUAL_SKUA_SUMMON; kind++) {
        s.list.items.back().spell = kind;
        s.go();
        for (int k = 0; k < s.lights.light().count; k++) {
            CHECK(s.lights.light().sources[k].height <= 2.1f);
        }
    }
}

TEST_CASE("light: who has a spell on him and his reflection know which light is his own, what is not lit does not ask")
{
    Lit s;
    DrawItem spell, reflection;

    s.stand(20, 24, 7);
    s.stand(20, 24, 7).effect = 0; /* (the glowing edge round him) */
    reflection.kind = DrawItem::Reflection;
    reflection.x = 20, reflection.y = 24, reflection.ch = 7;
    reflection.effect = (int)FX_LIGHTED;
    s.list.items.push_back(reflection);
    spell.kind = DrawItem::Spell;
    spell.x = 20, spell.y = 24, spell.ch = 7;
    spell.age16 = 16 * 12;
    spell.spell = SPELL_VISUAL_BLESS;
    s.list.items.push_back(spell);
    s.lamp(30, 30); /* a source before it that stays does not count */
    s.go();
    auto own = [&](int k) {
        return (unsigned)s.list.items[(size_t)k].effect >> FX_OWN_LIGHT_AT & FX_OWN_LIGHT;
    };
    CHECK(own(0) == 1);
    CHECK(own(1) == 0);
    CHECK(own(2) == 1);
    CHECK(own(3) == 0);
}

TEST_CASE("mirror: the picture in it, exchanged left and right, is that of who is turned about the wall")
{
    struct Step {
        int dir, x, y;
    };
    static constexpr Step steps[] = {{DX_UP, 0, -1},      {DX_DOWN, 0, 1},     {DX_LEFT, -1, 0},
                                     {DX_RIGHT, 1, 0},    {DX_LEFTUP, -1, -1}, {DX_LEFTDOWN, -1, 1},
                                     {DX_RIGHTUP, 1, -1}, {DX_RIGHTDOWN, 1, 1}};
    auto step = [](int dir) {
        return *std::find_if(std::begin(steps), std::end(steps), [&](const Step &s) { return s.dir == dir; });
    };

    for (const bool to_x : {false, true}) {
        for (const CharMotion &m : CHAR_MOTIONS) {
            for (int frame = 0; frame < m.pictures; frame++) {
                const int seen = mirrored_picture(m.first, PERSON + m.picture + frame, to_x) - PERSON;
                const auto as = std::find_if(CHAR_MOTIONS.begin(), CHAR_MOTIONS.end(), [&](const CharMotion &k) {
                    return seen >= k.picture && seen < k.picture + k.pictures;
                });

                REQUIRE(as != CHAR_MOTIONS.end());
                CHECK(as->kind == m.kind);
                CHECK(seen - as->picture == frame);
                for (const auto &[is, was] : {std::pair(as->from, m.from), {as->to, m.to}}) {
                    /* a picture exchanged left and right shows (-y, -x) of the map */
                    CHECK(-step(is).y == (to_x ? -1 : 1) * step(was).x);
                    CHECK(-step(is).x == (to_x ? 1 : -1) * step(was).y);
                }
            }
        }
        CHECK(mirrored_picture(-1, 77, to_x) == 77);
        CHECK(mirrored_picture(100000, 77, to_x) == 77);
    }
}

/* the three kinds of mirror there are */
static KnownSprites &with_mirrors(KnownSprites &sprites)
{
    sprites.add(1246, "things/hanging/mirror")
            .add(16552, "things/hanging/round_left")
            .add(16553, "things/hanging/round_right");
    sprites.say("things/hanging/mirror", "mirror = \"west\"\nglass = [[8, 31, 51]]\nimage_at = [-10, 10]");
    sprites.say("things/hanging/round_left", "mirror = \"south\"\nglass = [[8, 30, 35]]\nimage_at = [15, 12]");
    sprites.say("things/hanging/round_right", "mirror = \"west\"\nglass = [[10, 20, 29]]\nimage_at = [-15, 12]");
    sprites.read();
    return sprites;
}

TEST_CASE("mirror: who stands before it is seen in it, nobody behind it, too far away or beside it")
{
    KnownSprites sprites;
    struct Case {
        int sprite, x, y; /* the way out of the wall */
    };

    with_mirrors(sprites);
    for (const Case &c : {Case{1246, 0, -1}, Case{16553, 0, -1}, Case{16552, 1, 0}}) {
        Lit s;
        DrawItem glass;
        auto seen = [&](int dx, int dy) {
            s.list.items.resize(1);
            s.stand(20 + dx, 20 + dy);
            look_into_mirrors(s.list, 0, 0);
            return s.list.items[0].nr;
        };

        INFO("mirror ", c.sprite);
        glass.kind = DrawItem::Mirror;
        glass.x = glass.y = 20;
        glass.mirror = &app().sprites.facts(c.sprite).mirror;
        s.list.items.push_back(glass);
        CHECK(seen(c.x, c.y) != 0);
        CHECK(seen(3 * c.x, 3 * c.y) != 0);
        CHECK(seen(4 * c.x, 4 * c.y) == 0);
        CHECK(seen(-c.x, -c.y) == 0);
        for (const int beside : {-3, -1, 1, 3}) {
            for (const int away : {1, 2}) {
                CHECK(seen(away * c.x + beside * c.y, away * c.y + beside * c.x) == 0);
            }
        }
        /* the nearer one, when there are two */
        seen(2 * c.x, 2 * c.y);
        const int far = s.list.items[0].image_x;
        s.stand(20 + c.x, 20 + c.y, 8);
        look_into_mirrors(s.list, 0, 0);
        CHECK(s.list.items[0].image_x != far);
    }
}

TEST_CASE("mirror: a decoration that is one is drawn with its image behind the people before it")
{
    KnownSprites sprites;
    Lit s;

    with_mirrors(sprites);
    s.tile(20, 20).fg_sprite = WALL;
    s.tile(20, 20).decor = 16552;
    s.tile(21, 20).obj2 = PERSON;
    s.tile(21, 20).ch_nr = 7;
    gather_world(s.list, 1);
    int at = 0, frame = -1, image = -1, who = -1;
    for (const DrawItem &it : s.list.items) {
        if (it.kind == DrawItem::Mirror) {
            image = at;
        } else if (it.nr == 16552) {
            frame = at;
        } else if (it.kind == DrawItem::Sprite && it.nr == PERSON) {
            who = at;
        }
        at++;
    }
    CHECK(frame >= 0);
    CHECK(image == frame + 1);
    CHECK(who > image);
}

TEST_CASE("mirror: the image looks as who is before it, and goes back a little with him")
{
    KnownSprites sprites;
    struct Case {
        int sprite, x, y; /* the way out of the wall */
    };

    with_mirrors(sprites);
    for (const Case &c : {Case{1246, 0, -1}, Case{16553, 0, -1}, Case{16552, 1, 0}}) {
        Lit s;
        DrawItem glass;

        INFO("mirror ", c.sprite);
        glass.kind = DrawItem::Mirror;
        glass.x = glass.y = 20;
        glass.mirror = &app().sprites.facts(c.sprite).mirror;
        s.list.items.push_back(glass);
        DrawItem &who = s.stand(20 + c.x, 20 + c.y);
        who.alpha = 90, who.tint = 0x336699, who.effect |= 5;
        look_into_mirrors(s.list, 0, 0);
        const DrawItem near = s.list.items[0];
        CHECK(near.nr != 0);
        CHECK(near.alpha == 90);
        CHECK(near.tint == 0x336699);
        CHECK(near.effect == s.list.items[1].effect);
        CHECK(near.image_x == glass.mirror->image_x);
        CHECK(near.image_y == glass.mirror->image_y);
        CHECK(near.own_x == 16 * (c.x + c.y));
        CHECK(near.own_y == 8 * (c.x - c.y));

        s.list.items.resize(1);
        s.stand(20 + 3 * c.x, 20 + 3 * c.y);
        look_into_mirrors(s.list, 0, 0);
        const DrawItem far = s.list.items[0];
        /* two tiles further away: a fifth of one, away from who looks at the wall */
        CHECK(far.image_x == near.image_x + (c.x ? -3 : 3));
        CHECK(far.image_y == near.image_y - 2);
        CHECK(far.own_x == 3 * near.own_x);

        /* between two tiles, as he is drawn; the offset of all tiles is not his */
        s.list.items.resize(1);
        DrawItem &walks = s.stand(20 + c.x, 20 + c.y);
        walks.xoff = 4 + 16 * (c.x + c.y), walks.yoff = 3 + 8 * (c.x - c.y);
        look_into_mirrors(s.list, 4, 3);
        CHECK(s.list.items[0].own_x == 2 * near.own_x);
        CHECK(s.list.items[0].own_y == 2 * near.own_y);

        /* what is drawn with him but is not he */
        s.list.items.resize(1);
        s.stand(20 + c.x, 20 + c.y);
        s.list.items[1].nr = PERSON + 1;
        look_into_mirrors(s.list, 0, 0);
        CHECK(s.list.items[0].nr == 0);
    }
}
