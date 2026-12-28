/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Decorations, tables and the Terrain Builder's Decoration tab. */
#include "open_sprites.h"
#include "sitting.h"
#include "village.h"
#include "app/scenery_panel.h"
#include "world/art_library.h"
#include "world/chunk_writer.h"

namespace {

constexpr int WALL = 1156, TABLE = 1242, SHIELD = 16554, CUP = 9000;

/* the village, with a wall picture up the column x = 600 and a table at 605,600 */
void furnish(MapData &map)
{
    village(map);
    for (int y = 596; y <= 604; y++) {
        Tile &t = map.tiles[(size_t)(600 + y * MAP_SIZE)];

        t.fsprite = WALL;
        t.flags = (uint32_t)(MF_MOVEBLOCK | MF_SIGHTBLOCK);
    }
    Tile &table = map.tiles[(size_t)(605 + 600 * MAP_SIZE)];
    table.fsprite = TABLE;
    table.flags = (uint32_t)(MF_MOVEBLOCK | MF_SURFACE);
    table.item_y = -20;
}

int tile_at(int x, int y)
{
    return x + y * MAP_SIZE;
}

} // namespace

TEST_CASE("decorations: painted at the brush's shift, one undo step, picked up again with it, and saved")
{
    MapData map;
    furnish(map);
    Editor ed(map);

    ed.brush.layer = Layer::Decor;
    ed.brush.use_layer(Layer::Decor);
    ed.brush.sprite = SHIELD;
    ed.brush.right = -16;
    ed.brush.down = 8;
    ed.paint_rect(600, 596, 600, 597);
    CHECK(map.at(600, 596).decor == SHIELD);
    CHECK(map.at(600, 597).decor_x == -16);
    CHECK(map.at(600, 597).decor_y == 8);
    CHECK(map.at(600, 597).fsprite == WALL);
    bool empty = true;
    MapWriter numbers;
    std::string err;
    REQUIRE(map_numbers(map, plain_ids(), numbers, err));
    CHECK(chunk_text(map, numbers, 600 / CHUNK, 596 / CHUNK, empty)
                  .find(std::to_string(numbers.translate({.decor = SHIELD}).decor) + ", -16, 8]") != std::string::npos);
    ed.brush.sprite = 0;
    ed.brush.right = 3;
    ed.pick(600, 596);
    CHECK(ed.brush.sprite == SHIELD);
    CHECK(ed.brush.right == -16);
    ed.history.undo();
    CHECK(map.at(600, 596).decor == 0);
    CHECK(map.at(600, 596).decor_x == 0);
    ed.history.redo();
    CHECK(map.at(600, 596).decor == SHIELD);
    CHECK_FALSE(ed.fill(600, 596, err));
    CHECK_FALSE(err.empty());
}

TEST_CASE("decorations: each layer keeps its own sprite in the brush")
{
    MapData map;
    Editor ed(map);

    ed.brush.sprite = 1;
    ed.brush.use_layer(Layer::Decor);
    CHECK(ed.brush.sprite == 0);
    ed.brush.sprite = 2;
    ed.brush.use_layer(Layer::Fsprite);
    ed.brush.sprite = 3;
    ed.brush.use_layer(Layer::Floor);
    CHECK(ed.brush.sprite == 1);
    ed.brush.use_layer(Layer::Decor);
    CHECK(ed.brush.sprite == 2);
    ed.brush.use_layer(Layer::Fsprite);
    CHECK(ed.brush.sprite == 3);
}

TEST_CASE("decorations: moved by pixels and no further than a shift holds; a tile without one has none")
{
    MapData map;
    furnish(map);
    Editor ed(map);
    const std::set<int> tiles = {tile_at(600, 596), tile_at(600, 597)};

    ed.brush.layer = Layer::Decor;
    ed.brush.sprite = SHIELD;
    ed.paint_rect(600, 596, 600, 596);
    CHECK(ed.nudge_decor(tiles, 5, -200) == 1);
    CHECK(map.at(600, 596).decor_x == 5);
    CHECK(map.at(600, 596).decor_y == -Editor::MAX_SHIFT);
    CHECK(map.at(600, 597).decor_x == 0);
    CHECK(ed.place_decor(tiles, -3, 4) == 1);
    CHECK(map.at(600, 596).decor_x == -3);
    CHECK(map.at(600, 596).decor_y == 4);
    ed.history.undo();
    CHECK(map.at(600, 596).decor_x == 5);
}

TEST_CASE("tables: a painted one is a table as those on the map are, and another picture there is not")
{
    MapData map;
    furnish(map);
    Editor ed(map);

    ed.brush.layer = Layer::Fsprite;
    ed.brush.sprite = TABLE;
    ed.paint_rect(610, 600, 610, 600);
    CHECK((map.at(610, 600).flags & MF_SURFACE) != 0);
    CHECK(map.at(610, 600).item_y == -20);
    ed.brush.sprite = WALL;
    ed.paint_rect(610, 600, 610, 600);
    CHECK((map.at(610, 600).flags & MF_SURFACE) == 0);
    CHECK(map.at(610, 600).item_y == 0);
    CHECK(ed.set_table({tile_at(610, 600)}, true, 2, -12) == 1);
    CHECK((map.at(610, 600).flags & MF_SURFACE) != 0);
    CHECK(map.at(610, 600).item_x == 2);
    CHECK(map.at(610, 600).item_y == -12);
}

TEST_CASE("decorations: an item that does nothing becomes one, its picture where it was")
{
    MapData map;
    furnish(map);
    const int tmpl = village_template(map, 900, "name = \"Shield\"\nsprite = 16554\nflags = 1\n");
    const int potion = village_template(map, 901, "name = \"Potion\"\nsprite = 9000\nflags = 4\n");
    village_item(map, 90, 900, 601, 600);
    village_item(map, 91, 901, 602, 600);
    Editor ed(map);
    const int shield = map.item_at(601, 600);
    std::string err;

    (void)tmpl;
    (void)potion;
    CHECK_FALSE(ed.can_decorate(map.item_at(602, 600), 0, 0, err)); /* it can be taken */
    CHECK_FALSE(err.empty());
    REQUIRE(ed.make_decor(shield, -1, 0, err) == tile_at(600, 600));
    CHECK(map.item_at(601, 600) == -1);
    CHECK(map.at(600, 600).decor == SHIELD);
    CHECK(map.at(600, 600).decor_x == 16); /* a step up and left, taken back */
    CHECK(map.at(600, 600).decor_y == 8);
    CHECK((map.at(601, 600).flags & MF_MOVEBLOCK) != 0); /* what it blocked stays blocked */
    ed.history.undo();
    CHECK(map.item_at(601, 600) == shield);
    CHECK(map.at(600, 600).decor == 0);
    CHECK((map.at(601, 600).flags & MF_MOVEBLOCK) == 0);
}

TEST_CASE("decorations: copy and cut take them alone, and a selection by sprite finds and replaces them")
{
    MapData map;
    furnish(map);
    Editor ed(map);
    std::string err;

    ed.brush.layer = Layer::Decor;
    ed.brush.sprite = SHIELD;
    ed.brush.right = -16;
    ed.paint_rect(600, 596, 600, 596);
    SelectMask only;
    only.items = only.npcs = false;
    only.parts = PART_DECOR;
    CHECK(ed.select_rect(600, 596, 600, 604, only).tiles.size() == 1);
    REQUIRE(ed.move_region(600, 596, 600, 596, 600, 598, err, only));
    CHECK(map.at(600, 596).decor == 0);
    CHECK(map.at(600, 596).fsprite == WALL);
    CHECK(map.at(600, 598).decor == SHIELD);
    CHECK(map.at(600, 598).decor_x == -16);
    CHECK(ed.select_sprite(SHIELD, Layer::Decor, only).tiles.size() == 1);
    CHECK(ed.replace_sprite(Layer::Decor, SHIELD, CUP) == 1);
    CHECK(map.at(600, 598).decor == CUP);
    CHECK(map.at(600, 598).decor_x == -16);
}

TEST_CASE("decorations: the tab, a drag and the arrow keys move the chosen one by pixels, not by tiles")
{
    Sitting s;

    furnish(s.map());
    s.screen->press(ImGuiKey_Tab);
    s.screen->press(ImGuiKey_Tab);
    CHECK(s.desk->world_layer == WorldLayer::Decor);
    CHECK(s.picks().selection.mask.parts == PART_DECOR);
    s.desk->editor.brush.sprite = SHIELD;
    s.desk->editor.paint_rect(600, 600, 600, 600);
    s.desk->editor.brush.tool = Tool::Select;
    s.picks().selection.sel.tiles = {tile_at(600, 600)};
    s.screen->frame();
    s.screen->press(ImGuiKey_RightArrow);
    s.screen->press(ImGuiMod_Shift, ImGuiKey_UpArrow);
    CHECK(s.map().at(600, 600).decor_x == 1);
    CHECK(s.map().at(600, 600).decor_y == -8);
}

TEST_CASE("decorations: the form's places put a picture on a wall's face or a table")
{
    int right = 99, down = 99;

    hang(nullptr, HangOn::LeftFace, right, down);
    CHECK(right == -8);
    CHECK(down == -24);
    hang(nullptr, HangOn::RightFace, right, down);
    CHECK(right == 8);
    hang(nullptr, HangOn::Table, right, down);
    CHECK(right == 0);
    CHECK(down == -24);
}

TEST_CASE("decorations: a drag with the mouse moves the chosen one by as many pixels of the picture")
{
    Sitting s;

    furnish(s.map());
    s.desk->set_world_layer(WorldLayer::Decor);
    s.desk->editor.brush.sprite = SHIELD;
    s.desk->editor.paint_rect(600, 600, 600, 600);
    s.desk->editor.brush.tool = Tool::Select;
    s.picks().selection.sel.tiles = {tile_at(600, 600)};
    s.look_at(600, 600);
    s.point(600, 600);
    const Vec at = s.studio->tile_on_screen(600, 600);
    const double z = s.desk->view.camera.zoom;

    s.screen->hold(true);
    s.screen->move_to(at.x + 10 * z, at.y - 4 * z);
    s.screen->hold(false);
    CHECK(s.map().at(600, 600).decor == SHIELD);
    CHECK(s.map().at(600, 600).decor_x == 10);
    CHECK(s.map().at(600, 600).decor_y == -4);
}

TEST_CASE("decorations: their pictures count as used, and a missing one is reported")
{
    MapData map;
    furnish(map);
    Editor ed(map);

    ed.brush.layer = Layer::Decor;
    ed.brush.sprite = CUP;
    ed.paint_rect(600, 596, 600, 596);
    std::vector<SpriteUse> floors, fsprites, decors;
    sprite_usage(map, floors, fsprites, decors);
    REQUIRE(decors.size() == 1);
    CHECK(decors[0].sprite == CUP);
    CHECK(decors[0].count == 1);
    const SpriteFolder pictures("studio-test-cup");
    SpriteFiles files;
    std::string err;

    pictures.sprite(CUP, "things/cup");
    REQUIRE(files.scan(pictures.dir.string(), err, pictures.numbers));
    SpriteUses uses;

    uses.count(map, files.sprites());
    CHECK(uses.of("things/cup") == std::vector<std::string>{"1 map tile"});
}
