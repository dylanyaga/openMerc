/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The map on the screen: the projection, the camera, the minimap, what a click lands on, light and looks. */
#include "studio_test.h"

TEST_CASE("the projection puts a tile one step right and down from its x neighbour")
{
    const Vec a = tile_anchor(10, 20), b = tile_anchor(11, 20), c = tile_anchor(10, 21);

    CHECK(b.x - a.x == 16);
    CHECK(b.y - a.y == 8);
    CHECK(c.x - a.x == 16);
    CHECK(c.y - a.y == -8);
}

TEST_CASE("every tile is found again from its diamond's middle and from points inside the diamond")
{
    for (int y = 0; y < 1024; y += 37) {
        for (int x = 0; x < 1024; x += 41) {
            int tx, ty;
            const Vec m = tile_centre(x, y);

            world_to_tile(m, tx, ty);
            CHECK(tx == x);
            CHECK(ty == y);
            /* just inside the four corners of the diamond */
            const Vec in[4] = {{m.x + 14, m.y}, {m.x - 14, m.y}, {m.x, m.y + 6}, {m.x, m.y - 6}};

            for (const Vec &p : in) {
                world_to_tile(p, tx, ty);
                CHECK(tx == x);
                CHECK(ty == y);
            }
        }
    }
}

TEST_CASE("the camera maps the world to the screen and back at every zoom")
{
    for (double zoom : {1.0 / 16, 1.0 / 2, 1.0, 3.0}) {
        Camera cam;

        cam.centre = {1234.5, 678.25};
        cam.zoom = zoom;
        const Vec mid = {800, 450}, w = {2000.5, 300.75};
        const Vec back = cam.to_world(cam.to_screen(w, mid), mid);

        CHECK(std::fabs(back.x - w.x) < 1e-9);
        CHECK(std::fabs(back.y - w.y) < 1e-9);
        const Vec at_mid = cam.to_screen(cam.centre, mid);

        CHECK(at_mid.x == doctest::Approx(800));
        CHECK(at_mid.y == doctest::Approx(450));
    }
}

TEST_CASE("an object covers the floor's colour in proportion to what it covers")
{
    SpriteInfo floor;
    SpriteInfo wall;

    floor.ok = wall.ok = true;
    floor.r = 0;
    floor.g = 200;
    floor.b = 0;
    wall.r = 100;
    wall.g = 100;
    wall.b = 100;
    wall.coverage = 0.5f;
    CHECK(Overview::blend(floor, nullptr) == 0xff00c800u);
    CHECK(Overview::blend(floor, &wall) == 0xff646464u); /* fully covered: coverage 0.5 counts twice */
    wall.coverage = 0.25f;
    CHECK(Overview::blend(floor, &wall) == 0xff329632u); /* half way */
    wall.coverage = 0;
    CHECK(Overview::blend(floor, &wall) == 0xff00c800u);
}

TEST_CASE("the camera may rest on every tile of the map and not far outside it")
{
    for (int y : {0, 300, 1023}) {
        for (int x : {0, 512, 1023}) {
            Camera cam;

            cam.centre = tile_centre(x, y);
            const Vec was = cam.centre;

            clamp_camera(cam, 1024);
            CHECK(cam.centre.x == was.x);
            CHECK(cam.centre.y == was.y);
        }
    }
    Camera far;

    far.centre = {1e6, -1e6};
    clamp_camera(far, 1024);
    CHECK(far.centre.x == tile_centre(1023, 1023).x + 64);
    CHECK(far.centre.y == tile_centre(0, 1023).y - 64);
}

TEST_CASE("walls are what stands in the foreground and blocks sight, but for the trees")
{
    Scratch folder("studio-walls");
    NumberedSprites sprites;
    std::string err;

    std::ofstream(new_sprite(folder.dir, 1156, "scenery/walls/stone")) << "";
    std::ofstream(new_sprite(folder.dir, 320, "scenery/trees/palm")) << "";
    std::ofstream(folder.dir / "scenery/trees/palm.toml") << "sways = \"tree\"\n";
    REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err), err);
    CHECK(is_wall(sprites, 1156, 3));
    CHECK(is_wall(sprites, 1156, 2));
    CHECK_FALSE(is_wall(sprites, 1156, 1)); /* blocks only walking: a fence, a rock */
    CHECK_FALSE(is_wall(sprites, 320, 3));
    CHECK_FALSE(is_wall(sprites, 0, 3));
}

TEST_CASE("an item's light follows sight: a wall stops it, open ground gets strength over distance")
{
    MapData map;
    PlacedItem lamp;
    TomlValue light;

    light.type = TomlValue::Type::array;
    light.array = {int_value(100), int_value(0)};
    lamp.x = 100;
    lamp.y = 100;
    lamp.number = 1;
    table_set(lamp.table, "light", light);
    map.items.push_back(lamp);
    map.link_item(0);
    for (int y = 90; y <= 110; y++) { /* a wall along x = 103 */
        map.tiles[(size_t)103 + (size_t)y * MAP_SIZE].flags = 2;
    }
    LightMap lm;

    lm.compute(map, 90, 90, 110, 110);
    CHECK(lm.at(100, 100) == 100);
    CHECK(lm.at(98, 100) == 100 / (2 * 2)); /* sight distance 2 (the next tile is ring 1 + 1), two tiles away */
    CHECK(lm.at(103, 100) > 0);             /* the wall itself is lit from the near side */
    CHECK(lm.at(105, 100) == 0);            /* behind the wall */
    CHECK(lm.at(100, 106) > 0);
    CHECK(lm.at(100, 112) == 0); /* beyond LIGHTDIST (and outside the rectangle) */
}

TEST_CASE("the minimap: a point goes to the picture and back at every zoom, in both drawings")
{
    for (const bool iso : {false, true}) {
        for (const double zoom : {1.0, 2.0, 4.0, 8.0}) {
            MiniMap mm;

            mm.iso = iso;
            mm.zoom = zoom;
            mm.centre_on(tile_centre(300, 700));
            const Vec p = mm.to_picture(tile_centre(300, 700));
            const Vec back = mm.from_picture(p);
            int tx, ty;

            world_to_tile(back, tx, ty);
            CHECK(tx == 300);
            CHECK(ty == 700);
            /* the map's middle, centred, is in the middle of the picture */
            mm.centre_on(tile_centre(511.5, 511.5));
            const Vec mid = mm.to_picture(tile_centre(511.5, 511.5));

            CHECK(mid.x == doctest::Approx(mm.size / 2).epsilon(0.001));
            CHECK(mid.y == doctest::Approx(mm.height() / 2).epsilon(0.001));
        }
    }
}

TEST_CASE("the minimap: the shown part stays inside the picture at the map's corners")
{
    for (const bool iso : {false, true}) {
        MiniMap mm;

        mm.iso = iso;
        mm.zoom = 4;
        for (const Vec c : {tile_centre(0, 0), tile_centre(1023, 1023), tile_centre(0, 1023), tile_centre(1023, 0)}) {
            mm.centre_on(c);
            CHECK(mm.origin.x >= 0);
            CHECK(mm.origin.y >= 0);
            CHECK(mm.origin.x + mm.shown().x <= mm.size + 1e-9);
            CHECK(mm.origin.y + mm.shown().y <= mm.height() + 1e-9);
        }
        mm.zoom = 1;
        mm.centre_on(tile_centre(10, 10));
        CHECK(mm.origin.x == 0);
        CHECK(mm.origin.y == 0);
    }
    CHECK(MiniMap::step(1, -1) == 1);
    CHECK(MiniMap::step(1, 1) == 2);
    CHECK(MiniMap::step(8, 1) == 8);
    CHECK(MiniMap::step(8, -1) == 4);
}

TEST_CASE("picking: a click lands on the topmost target that is shown, and nothing else")
{
    const Visible all;
    const auto everything_under = [](Found) {
        return true;
    };
    const auto only = [](Found kind) {
        return [kind](Found k) {
            return k == kind;
        };
    };

    /* an NPC stands over an item over a wall over the floor: the NPC wins, then each in turn when it is not a target */
    Targets t = {true, true, true, true};
    CHECK(pick_under(t, all, everything_under) == Found::Npc);
    t.npc = false;
    CHECK(pick_under(t, all, everything_under) == Found::Item);
    t.item = false;
    CHECK(pick_under(t, all, everything_under) == Found::Fsprite);
    t.fsprite = false;
    CHECK(pick_under(t, all, everything_under) == Found::Floor);
    t.floor = false;
    CHECK(pick_under(t, all, everything_under) == Found::None);

    /* a see-through wall over a floor: with the walls hidden the floor is taken */
    Visible hidden;

    hidden.fsprite = false;
    const Targets walls_and_floor = {false, false, true, true};
    CHECK(pick_under(walls_and_floor, all, everything_under) == Found::Fsprite);
    CHECK(pick_under(walls_and_floor, hidden, everything_under) == Found::Floor);
    /* a kind that is not under the cursor lets the next one through; a kind that is no target is never asked */
    CHECK(pick_under(walls_and_floor, all, only(Found::Floor)) == Found::Floor);
    int asked = 0;

    pick_under(Targets{false, false, false, true}, all, [&](Found) {
        asked++;
        return true;
    });
    CHECK(asked == 1);
    /* floors that are not shown cannot be picked either */
    Visible no_floor;

    no_floor.floor = false;
    CHECK(pick_under(Targets{false, false, false, true}, no_floor, everything_under) == Found::None);
}

TEST_CASE("the look of a record: alpha 0 is solid, a tint multiplies, none leaves the colours")
{
    float c[4];

    look_colour(0, 0, c);
    CHECK(c[0] == 1.f);
    CHECK(c[3] == 1.f);
    look_colour(128, 0xFF8000, c);
    CHECK(c[0] == 1.f);
    CHECK(c[1] == doctest::Approx(128.f / 255.f));
    CHECK(c[2] == 0.f);
    CHECK(c[3] == doctest::Approx(128.f / 255.f));
    look_colour(255, 1, c); /* the nearest to black: a tint of 000001 */
    CHECK(c[0] == 0.f);
    CHECK(c[3] == 1.f);
}
