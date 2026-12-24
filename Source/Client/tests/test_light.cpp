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

#include <cmath>
#include <set>

#include "core/compat.h"
#include "game_scene.h"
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
        Art wall{"Wall", ArtKind::Wall, WALL, 2}, window{"Window", ArtKind::Wall, WINDOW, 2};
        Art door{"Door", ArtKind::Object, DOOR, 2}, lamp{"Lamp", ArtKind::Object, LAMP, 1};

        wall.light.form = ArtForm::Wall;
        window.light.form = ArtForm::Window;
        door.light.form = ArtForm::DoorX;
        lamp.light.flame = 10;
        forms.set({wall, window, door, lamp});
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
        it.casts = true;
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

    Art fence{"Fence", ArtKind::Wall, 40, 1};
    fence.light = {ArtForm::FenceNE, -1, 3, -2};
    s.forms.set({fence});
    CHECK(s.forms.caster(40).fence == (FENCE_NORTH | FENCE_EAST));
    CHECK(s.forms.caster(40).stand_x == 3);
    CHECK(s.forms.caster(40).stand_y == -2);
    CHECK(s.forms.form(WALL) == ArtForm::Thing);
    std::string err;
    CHECK_FALSE(s.forms.load("no/such/file.toml", err));
    CHECK(err.find("no/such/file.toml") != std::string::npos);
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
    s.stand(21, 24, 8).casts = false;
    s.stand(22, 24, 9, CARPET);
    s.stand(23, 24, 10, WALL); /* (the light map has its shadow) */
    s.go();
    CHECK(s.shadows().empty());
    s.stand(24, 24, 11).alpha = 255;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
}

TEST_CASE("light: the sun throws shadows in the open only, and a lamp there hardly shows by day")
{
    Lit s;

    s.lamp(20, 20);
    s.stand(20, 24);
    s.go();
    const float night = s.lights.light().sources[0].strength;
    CHECK(night == 120);
    s.lights.time = 14 * SKY_HOUR;
    s.go();
    CHECK(s.shadows().count(-1) == 1);
    CHECK(s.lights.light().sources[0].strength < night / 4);
    s.tile(20, 24).flags = s.tile(20, 20).flags = ROOFED;
    s.go();
    CHECK(s.shadows() == std::multiset<int>{0});
    CHECK(s.lights.light().sources[0].strength == night);
    CHECK((s.told(20, 24, 3) & TILE_ROOF) != 0);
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

TEST_CASE("mirror: who stands before it is seen in it, nobody behind it, too far away or beside it")
{
    struct Case {
        int sprite, x, y; /* the way out of the wall */
    };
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
        glass.mirror = mirror_of(c.sprite);
        REQUIRE(glass.mirror != nullptr);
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
    CHECK(mirror_of(1247) == nullptr);
    CHECK(mirror_of(0) == nullptr);
}

TEST_CASE("mirror: a decoration that is one is drawn with its image behind the people before it")
{
    Lit s;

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
