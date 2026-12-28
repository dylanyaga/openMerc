/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Painting: the brush, fills, layers, undo. */
#include "open_sprites.h"
#include "village.h"

TEST_CASE("editing: a pencil stroke is one undo step and undo and redo restore the tiles")
{
    MapData map;
    Editor ed(map);

    ed.brush.tool = Tool::Pencil;
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 77;
    ed.brush.size = 1;
    ed.begin_stroke();
    ed.stroke_to(10, 10);
    ed.stroke_to(14, 10); /* a fast drag: the tiles between are painted too */
    ed.end_stroke();
    for (int x = 10; x <= 14; x++) {
        CHECK(map.at(x, 10).sprite == 77);
    }
    CHECK(map.at(15, 10).sprite == 0);
    CHECK(ed.history.dirty_chunks() == 1);
    CHECK(ed.history.undo());
    for (int x = 10; x <= 14; x++) {
        CHECK(map.at(x, 10).sprite == 0);
    }
    CHECK_FALSE(ed.history.can_undo());
    CHECK(ed.history.redo());
    CHECK(map.at(12, 10).sprite == 77);
    CHECK_FALSE(ed.history.can_redo());

    /* Escape in the middle of a stroke takes it back and leaves the earlier steps alone */
    ed.brush.sprite = 88;
    ed.begin_stroke();
    ed.stroke_to(20, 20);
    ed.stroke_to(22, 20);
    CHECK(map.at(21, 20).sprite == 88);
    ed.cancel_stroke();
    CHECK_FALSE(ed.stroking());
    CHECK(map.at(21, 20).sprite == 0);
    CHECK_FALSE(ed.history.can_redo());
    CHECK(map.at(12, 10).sprite == 77); /* the stroke before is still there */
    ed.begin_stroke();                  /* a stroke that changed nothing takes nothing back */
    ed.cancel_stroke();
    CHECK(map.at(12, 10).sprite == 77);
}

TEST_CASE("editing: undo, redo or another edit in the middle of a stroke ends it first, and all can be taken back")
{
    MapData map;
    map.tiles.assign((size_t)MAP_SIZE * MAP_SIZE, Tile());
    Editor ed(map);
    auto paint = [&](int zone, int x) {
        ed.brush.zone = zone;
        ed.begin_stroke();
        ed.stroke_to(x, 5);
    };

    ed.brush.layer = Layer::Zone;
    paint(1, 5);
    ed.end_stroke();
    paint(2, 5);
    ed.history.undo(); /* Ctrl+Z with the button held: what the stroke painted goes */
    CHECK(!ed.stroking());
    CHECK(map.at(5, 5).zone == 1);
    ed.stroke_to(6, 5); /* the mouse still moves */
    CHECK(map.at(6, 5).zone == 0);

    paint(3, 7);
    ed.paint_rect(8, 5, 9, 5); /* another edit */
    CHECK(map.at(9, 5).zone == 3);
    ed.history.undo();
    CHECK(map.at(9, 5).zone == 0);
    CHECK(map.at(7, 5).zone == 3);
    while (ed.history.undo()) {
    }
    CHECK(map.at(5, 5).zone == 0);
    CHECK(map.at(7, 5).zone == 0);
}

TEST_CASE("editing: a new change drops the redo steps")
{
    MapData map;
    Editor ed(map);

    ed.brush.layer = Layer::Zone;
    ed.brush.zone = 3;
    ed.paint_rect(0, 0, 1, 1);
    ed.history.undo();
    CHECK(ed.history.can_redo());
    ed.paint_rect(5, 5, 5, 5);
    CHECK_FALSE(ed.history.can_redo());
    CHECK(map.at(5, 5).zone == 3);
    CHECK(map.at(0, 0).zone == 0);
}

TEST_CASE("editing: the pencil's square is centred and cut at the map's edge")
{
    MapData map;
    Editor ed(map);

    ed.brush.layer = Layer::Fsprite;
    ed.brush.sprite = 9;
    ed.brush.size = 3;
    ed.begin_stroke();
    ed.stroke_to(0, 0);
    ed.end_stroke();
    CHECK(map.at(0, 0).fsprite == 9);
    CHECK(map.at(1, 1).fsprite == 9);
    CHECK(map.at(2, 2).fsprite == 0);
    ed.brush.size = 4; /* even sizes reach one more tile to the high side */
    ed.begin_stroke();
    ed.stroke_to(10, 10);
    ed.end_stroke();
    CHECK(map.at(9, 9).fsprite == 9);
    CHECK(map.at(12, 12).fsprite == 9);
    CHECK(map.at(8, 8).fsprite == 0);
    CHECK(map.at(13, 13).fsprite == 0);
}

TEST_CASE("editing: flags are set and cleared bit by bit and leave the others alone")
{
    MapData map;
    Editor ed(map);

    map.tiles[0].flags = 0x8000u | 4;
    ed.brush.layer = Layer::Flags;
    ed.brush.flag_bit = 0;
    ed.brush.flag_on = true;
    ed.paint_rect(0, 0, 2, 0);
    CHECK(map.at(0, 0).flags == (0x8000u | 4 | 1));
    CHECK(map.at(2, 0).flags == 1);
    ed.brush.flag_on = false;
    ed.paint_rect(0, 0, 0, 0);
    CHECK(map.at(0, 0).flags == (0x8000u | 4));
    ed.brush.flag_bit = 31;
    ed.brush.flag_on = true;
    ed.paint_rect(1, 0, 1, 0);
    CHECK(map.at(1, 0).flags == (1u | 0x80000000u));
}

TEST_CASE("editing: a fill takes the connected tiles that hold the same value and no others")
{
    MapData map;
    Editor ed(map);

    for (int y = 0; y < 6; y++) { /* a wall of sprite 5 at x = 3 splits the strip 0..5 */
        map.tiles[(size_t)(3 + y * MAP_SIZE)].sprite = 5;
    }
    for (int x = 0; x < 3; x++) {
        for (int y = 0; y < 6; y++) {
            map.tiles[(size_t)(x + y * MAP_SIZE)].sprite = 1;
        }
    }
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 2;
    std::string err;

    REQUIRE(ed.fill(0, 0, err));
    CHECK(map.at(2, 5).sprite == 2);
    CHECK(map.at(3, 0).sprite == 5);
    CHECK(map.at(4, 0).sprite == 0);
    CHECK(ed.history.undo());
    CHECK(map.at(2, 5).sprite == 1);
}

TEST_CASE("editing: a fill of too large a region is refused and changes nothing")
{
    MapData map;
    Editor ed(map);

    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 2;
    std::string err;

    CHECK_FALSE(ed.fill(500, 500, err)); /* the whole empty map is one region */
    CHECK(err.find("larger") != std::string::npos);
    CHECK(map.at(500, 500).sprite == 0);
    CHECK_FALSE(ed.history.dirty());
}

TEST_CASE("editing: each layer keeps its own brush sprite, and a sprite only the other layer uses is refused")
{
    MapData map;
    Editor ed(map);

    ed.brush.layer = Layer::Floor;
    ed.brush.variants = false;
    ed.brush.sprite = 10;
    ed.paint_rect(16, 16, 24, 24);
    for (int y = 16; y <= 24; y++) {
        for (int x = 16; x <= 24; x++) {
            CHECK(map.at(x, y).sprite == 10);
        }
    }
    /* the other layer has its own choice: the floor's sprite is not painted as an fsprite */
    ed.brush.layer = Layer::Fsprite;
    ed.brush.use_layer(Layer::Fsprite);
    CHECK(ed.brush.sprite == 0);
    ed.brush.sprite = 500;
    ed.brush.layer = Layer::Floor;
    ed.brush.use_layer(Layer::Floor);
    CHECK(ed.brush.sprite == 10);
}

TEST_CASE("editing: the background is painted with ground, the foreground with scenery, decorations with anything")
{
    MapData map;
    Editor ed(map);
    const SpriteFolder folder("studio-fits");
    NumberedSprites sprites;
    std::string err;

    for (const auto &[number, name] :
         std::map<int, std::string>{{10, "ground/grass"}, {20, "scenery/wall"}, {30, "things/lamp"}}) {
        folder.sprite(number, name);
    }
    REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err, folder.numbers), err);
    ed.sprites = &sprites;
    CHECK(ed.sprite_fits(Layer::Floor, 10));
    CHECK_FALSE(ed.sprite_fits(Layer::Fsprite, 10));
    CHECK(ed.sprite_fits(Layer::Fsprite, 20));
    CHECK_FALSE(ed.sprite_fits(Layer::Floor, 20));
    CHECK_FALSE(ed.sprite_fits(Layer::Floor, 30));
    CHECK_FALSE(ed.sprite_fits(Layer::Fsprite, 30));
    for (const int nr : {0, 10, 20, 30}) {
        CHECK(ed.sprite_fits(Layer::Decor, nr));
    }
    CHECK(ed.sprite_fits(Layer::Floor, 0)); /* nothing: it erases */
    CHECK(ed.sprite_fits(Layer::Fsprite, 0));
    ed.brush.variants = false;
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 20; /* a wall as a floor: refused */
    ed.paint_rect(8, 8, 9, 9);
    CHECK(map.at(8, 8).sprite == 0);
    ed.brush.layer = Layer::Fsprite;
    ed.brush.sprite = 10; /* a floor as a wall: refused */
    ed.paint_rect(8, 8, 9, 9);
    CHECK(map.at(8, 8).fsprite == 0);
    Selection sel;

    sel.tiles.insert(8 + 8 * MAP_SIZE);
    CHECK(ed.set_layer(sel, Layer::Fsprite, 10) == 0);
    CHECK(map.at(8, 8).fsprite == 0);
    /* painting a floor leaves the fsprite and the flags alone */
    map.tiles[(size_t)(8 + 8 * MAP_SIZE)].fsprite = 20;
    map.tiles[(size_t)(8 + 8 * MAP_SIZE)].flags = 3;
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 10;
    ed.paint_rect(8, 8, 8, 8);
    CHECK(map.at(8, 8).sprite == 10);
    CHECK(map.at(8, 8).fsprite == 20);
    CHECK(map.at(8, 8).flags == 3);
}

TEST_CASE("editing: the eyedropper takes the value of the current layer")
{
    MapData map;
    Editor ed(map);

    map.tiles[(size_t)(5 + 5 * MAP_SIZE)].sprite = 40;
    map.tiles[(size_t)(5 + 5 * MAP_SIZE)].fsprite = 41;
    map.tiles[(size_t)(5 + 5 * MAP_SIZE)].zone = 2;
    ed.brush.layer = Layer::Floor;
    ed.pick(5, 5);
    CHECK(ed.brush.sprite == 40);
    ed.brush.layer = Layer::Fsprite;
    ed.pick(5, 5);
    CHECK(ed.brush.sprite == 41);
    ed.brush.layer = Layer::Zone;
    ed.pick(5, 5);
    CHECK(ed.brush.zone == 2);
}

TEST_CASE("the floor brush puts down a variant of a ground that has them")
{
    MapData map;
    std::string err;

    village(map);
    Editor ed(map);
    std::set<int> seen;
    const SpriteFolder folder("studio-street");
    NumberedSprites sprites;

    for (int i = 0; i < 9; i++) {
        folder.sprite(542 + i, "ground/street." + std::to_string(i + 1));
    }
    std::ofstream(folder.dir / "ground/street.toml") << "paint = \"random\"\n";
    REQUIRE_MESSAGE(sprites.load(folder.dir.string(), err, folder.numbers), err);
    ed.sprites = &sprites;
    ed.brush.layer = Layer::Floor;
    ed.brush.tool = Tool::Pencil;
    ed.brush.sprite = 542;
    ed.seed(7);
    for (int i = 0; i < 40; i++) {
        ed.begin_stroke();
        ed.stroke_to(100 + i, 100);
        ed.end_stroke();
        seen.insert(map.at(100 + i, 100).sprite);
    }
    CHECK(seen.size() > 3);
    for (int s : seen) {
        CHECK(s >= 542);
        CHECK(s < 551);
    }
    ed.brush.variants = false;
    ed.begin_stroke();
    ed.stroke_to(100, 101);
    ed.end_stroke();
    CHECK(map.at(100, 101).sprite == 542);
}

TEST_CASE("a step rolled back leaves the map, the redo steps and what is unsaved as they were")
{
    MapData map;

    village(map);
    History h(map);
    Tile t = map.at(600, 700);
    const int items = (int)map.items.size();

    t.zone = 2;
    h.begin();
    h.change_tile(600, 700, t);
    h.commit();
    h.undo();
    h.reset(); /* as after a save */
    h.begin();
    h.change_tile(601, 700, t);
    h.commit();
    h.undo();
    const std::vector<std::string> unsaved = h.unsaved_files();

    PlacedItem gone = map.items[0];

    gone.deleted = true;
    h.begin();
    h.change_tile(300, 300, t); /* another chunk */
    h.change_item(0, gone);
    PlacedItem fresh = map.items[1];

    fresh.number = 9000;
    h.add_item(fresh);
    h.roll_back();
    CHECK(map.at(300, 300).zone == 0);
    CHECK_FALSE(map.items[0].deleted);
    CHECK(map.item_at(map.items[0].x, map.items[0].y) == 0);
    CHECK(map.items[(size_t)items].deleted); /* the placeholder */
    CHECK(h.unsaved_files() == unsaved);
    CHECK_FALSE(h.can_undo());
    CHECK(h.redo());
    CHECK(map.at(601, 700).zone == 2);
}

TEST_CASE("a pole that cannot be made leaves nothing behind")
{
    MapData map;

    village(map);
    Editor ed(map);
    std::string err;
    const size_t items = map.items.size();

    map.items.back().number = MAXITEM - 1; /* no number is left for the item */
    CHECK(add_pole(ed, 600, 700, 5000, err) == -1);
    CHECK_FALSE(err.empty());
    CHECK(map.items.size() == items);
    CHECK(map.item_at(600, 700) < 0);
    CHECK_FALSE(ed.history.can_undo());
    CHECK_FALSE(ed.history.dirty());
}
