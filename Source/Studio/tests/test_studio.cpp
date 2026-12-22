/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <regex>
#include "app/workspace.h"
#include "edit/editor.h"
#include "edit/save_plan.h"
#include "world/content_check.h"
#include "gfx/legacy_pack.h"
#include "gfx/sprite_files.h"
#include "view/minimap.h"
#include "view/overview.h"
#include "view/pick.h"
#include "app/sprite_label.h"
#include "world/sprite_names.h"
#include "view/projection.h"
#include "Common/area_text.h"
#include "world/map_check.h"
#include "world/place_search.h"
#include "Common/content_read.h"
#include "Common/ground.h"
#include "Common/zone_text.h"
#include "Common/recipe_text.h"
#include "Common/zone_text.h"
#include "Common/content_text.h"
#include "world/area_names.h"
#include "world/chunk_writer.h"
#include "world/field_labels.h"
#include "world/named_flags.h"
#include "world/light.h"
#include "world/map_data.h"
#include "world/map_flags.h"
#include "world/record_file.h"
#include "world/sprite_kinds.h"
#include "world/template_filter.h"
#include "world/item_family.h"
#include "world/item_draft.h"
#include "world/anim.h"
#include "world/art_library.h"
#include "gfx/art_fit.h"
#include "gfx/art_import.h"
#include "world/item_types.h"
#include "world/npc_draft.h"
#include "world/list_order.h"
#include "world/field_groups.h"
#include "world/field_help.h"
#include "world/field_refs.h"
#include "Common/record_fields.h"
#include "app/studio_settings.h"
#include "world/portals.h"
#include "world/loot.h"
#include "world/loot_draft.h"
#include "world/spawners.h"
#include "world/spawner_draft.h"
#include "world/spawn_templates.h"
#include "world/poles.h"
#include "world/shrines.h"
#include "Common/labels.h"

namespace fs = std::filesystem;

namespace {

const std::string REPO = std::string(STUDIO_SOURCE_DIR) + "/..";
const std::string CONTENT = REPO + "/Server/content";
const std::string GFX = REPO + "/../Resources/Graphics";

/* a scratch content folder with one chunk file */
struct Scratch {
    fs::path dir;

    Scratch(const char *name) : dir(fs::temp_directory_path() / name)
    {
        fs::remove_all(dir);
        fs::create_directories(dir / "map");
    }
    ~Scratch()
    {
        fs::remove_all(dir);
    }
    void write(const char *file, const std::string &text)
    {
        std::ofstream(dir / file) << text;
    }
};

std::string layer(const char *key, int value, int rows = 32, int cols = 32)
{
    std::string s = std::string(key) + " = [\n";

    for (int y = 0; y < rows; y++) {
        s += "  [";
        for (int x = 0; x < cols; x++) {
            s += (x ? ", " : "") + std::to_string(value);
        }
        s += "],\n";
    }
    return s + "]\n";
}

} // namespace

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

TEST_CASE("flag names list the set bits, named or not")
{
    CHECK(flag_names(0) == "");
    CHECK(flag_names(1) == "MOVEBLOCK");
    CHECK(flag_names(1 | 4) == "MOVEBLOCK, INDOORS");
    CHECK(flag_names(1u << 12) == "bit 12");
    CHECK(flag_names(1u << 31) == "bit 31");
}

TEST_CASE("the server's content loads whole, with the values the files hold")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    CHECK(map.chunk_files == 1024);
    /* chunk 00-07, tile x 30, y 224 + 12: the first row with 1158 at the right edge (see the file) */
    CHECK(map.at(30, 224 + 12).sprite == 1158);
    CHECK(map.at(0, 224).sprite == 1008);
    CHECK(map.at(16, 224 + 2).fsprite == 1156);
    CHECK(map.at(0, 224 + 2).fsprite == 0);
    /* item 3, "Fire in Bowl", stands at 808,791 */
    bool found = false;

    for (int i = map.item_at(808, 791); i >= 0; i = map.items[(size_t)i].next) {
        if (map.items[(size_t)i].number == 3) {
            found = true;
            CHECK(map.items[(size_t)i].name == "Fire in Bowl");
            CHECK(map.items[(size_t)i].sprite == 16510);
        }
    }
    CHECK(found);
    /* the content holds nothing that can be picked up: what lies about in a world is not dumped into it */
    CHECK(map.loose_items == 0);
    for (const PlacedItem &it : map.items) {
        CHECK((table_int(it.table, "flags") & IF_TAKE_BIT) == 0);
    }
    CHECK(map.zones.size() >= 2);
    CHECK(map.zones.at(1).name == "Strange Forest");
    CHECK(map.at(15 * 32 + 5, 7 * 32 + 5).zone != 65535); /* the zone layer is read without damage */
}

TEST_CASE("an item that can be picked up is not loaded, and its number stays taken")
{
    Scratch s("studio-test-loose-item");

    fs::create_directories(s.dir / "items");
    s.write("items/000007-loot.toml", "used = 1\nflags = " + std::to_string(IF_TAKE_BIT) + "\nx = 3\ny = 4\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), err));
    CHECK(map.loose_items == 1);
    CHECK(map.loose_top == 7);
    CHECK(map.item_at(3, 4) < 0);
}

TEST_CASE("a chunk with a short row is refused with its file name and the row")
{
    Scratch s("studio-test-short-row");

    s.write("map/00-00.toml", layer("sprite", 7, 32, 31));
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), err));
    CHECK(err.find("00-00.toml") != std::string::npos);
    CHECK(err.find("sprite: expected 32 rows of 32 numbers") != std::string::npos);
}

TEST_CASE("a chunk with too few rows is refused")
{
    Scratch s("studio-test-few-rows");

    s.write("map/03-02.toml", layer("sprite", 7, 31, 32));
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), err));
    CHECK(err.find("03-02.toml") != std::string::npos);
}

TEST_CASE("a chunk's layers land on the right tiles and a missing zone stays empty")
{
    Scratch s("studio-test-layers");

    s.write("map/02-01.toml", layer("sprite", 11) + layer("fsprite", 0) + layer("flags", 5));
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), err));
    CHECK(map.at(2 * 32, 32).sprite == 11);
    CHECK(map.at(2 * 32 + 31, 32 + 31).flags == 5);
    CHECK(map.at(2 * 32 + 31, 32 + 31).fsprite == 0);
    CHECK(map.at(0, 0).sprite == 0); /* no file: empty */
    CHECK(map.at(3 * 32, 32).sprite == 0);
}

TEST_CASE("a file that is not a chunk name is refused")
{
    Scratch s("studio-test-bad-name");

    s.write("map/abc.toml", "");
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), err));
    CHECK(err.find("abc.toml") != std::string::npos);
}

TEST_CASE("a folder that is not content is refused")
{
    MapData map;
    std::string err;

    CHECK_FALSE(map.load("/nonexistent-studio-test-folder", err));
    CHECK(err.find("map") != std::string::npos);
}

TEST_CASE("an item off the map is refused")
{
    Scratch s("studio-test-item-off");

    fs::create_directories(s.dir / "items");
    s.write("items/000001-lost.toml", "name = \"Lost\"\nx = 5000\ny = 3\nsprite = [4, 0]\n");
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), err));
    CHECK(err.find("000001-lost.toml") != std::string::npos);
}

TEST_CASE("items on one tile are chained in file order")
{
    Scratch s("studio-test-item-chain");

    fs::create_directories(s.dir / "items");
    s.write("items/000001-a.toml", "name = \"A\"\nx = 5\ny = 3\nsprite = [4, 0]\n");
    s.write("items/000002-b.toml", "name = \"B\"\nx = 5\ny = 3\nsprite = [6, 0]\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), err));
    const int first = map.item_at(5, 3);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "A");
    REQUIRE(map.items[(size_t)first].next >= 0);
    CHECK(map.items[(size_t)map.items[(size_t)first].next].name == "B");
    CHECK(map.items[(size_t)map.items[(size_t)first].next].next == -1);
}

TEST_CASE("the sprite files are found and a sprite's size and colour are read")
{
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(GFX, err));
    CHECK(files.count() > 10000);
    CHECK(files.path(0) == "");
    CHECK(files.path(99999) == "");
    const SpriteInfo floor = read_sprite_info(files.path(1008));

    REQUIRE(floor.ok);
    CHECK(floor.w == 32);
    CHECK(floor.h == 32);
    CHECK(floor.coverage > 0.2f); /* the diamond: a quarter of the box */
    CHECK(floor.coverage < 0.3f);
    const SpriteInfo tall = read_sprite_info(files.path(1156));

    CHECK(tall.w == 32);
    CHECK(tall.h == 64);
    CHECK_FALSE(read_sprite_info("/nonexistent.png").ok);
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

namespace {

std::string slurp(const fs::path &p)
{
    std::ifstream f(p, std::ios::binary);
    std::string s{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};

    return s;
}

} // namespace

TEST_CASE("every chunk is written back byte for byte as the server wrote it")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    int checked = 0;

    for (int cy = 0; cy < 32; cy++) {
        for (int cx = 0; cx < 32; cx++) {
            char name[32];
            bool empty;

            snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
            const std::string text = chunk_text(map, cx, cy, empty);
            const fs::path file = fs::path(CONTENT) / "map" / name;

            if (fs::exists(file)) {
                CHECK_FALSE(empty);
                CHECK(text == slurp(file));
                checked++;
            } else {
                CHECK(empty);
            }
        }
    }
    CHECK(checked == 1024);
}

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
    CHECK(ed.dirty_chunks() == 1);
    CHECK(ed.undo());
    for (int x = 10; x <= 14; x++) {
        CHECK(map.at(x, 10).sprite == 0);
    }
    CHECK_FALSE(ed.can_undo());
    CHECK(ed.redo());
    CHECK(map.at(12, 10).sprite == 77);
    CHECK_FALSE(ed.can_redo());

    /* Escape in the middle of a stroke takes it back and leaves the earlier steps alone */
    ed.brush.sprite = 88;
    ed.begin_stroke();
    ed.stroke_to(20, 20);
    ed.stroke_to(22, 20);
    CHECK(map.at(21, 20).sprite == 88);
    ed.cancel_stroke();
    CHECK_FALSE(ed.stroking());
    CHECK(map.at(21, 20).sprite == 0);
    CHECK_FALSE(ed.can_redo());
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
    ed.undo(); /* Ctrl+Z with the button held: what the stroke painted goes */
    CHECK(!ed.stroking());
    CHECK(map.at(5, 5).zone == 1);
    ed.stroke_to(6, 5); /* the mouse still moves */
    CHECK(map.at(6, 5).zone == 0);

    paint(3, 7);
    ed.paint_rect(8, 5, 9, 5); /* another edit */
    CHECK(map.at(9, 5).zone == 3);
    ed.undo();
    CHECK(map.at(9, 5).zone == 0);
    CHECK(map.at(7, 5).zone == 3);
    while (ed.undo()) {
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
    ed.undo();
    CHECK(ed.can_redo());
    ed.paint_rect(5, 5, 5, 5);
    CHECK_FALSE(ed.can_redo());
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
    CHECK(ed.undo());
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
    CHECK_FALSE(ed.dirty());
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

TEST_CASE("editing: a wall is no floor and a floor is no wall; new sprites fit both")
{
    MapData map;
    Editor ed(map);

    map.tiles[(size_t)(1 + 1 * MAP_SIZE)].sprite = 10;  /* only ever a floor */
    map.tiles[(size_t)(2 + 2 * MAP_SIZE)].fsprite = 20; /* only ever a wall */
    map.tiles[(size_t)(3 + 3 * MAP_SIZE)].sprite = 30;
    map.tiles[(size_t)(4 + 4 * MAP_SIZE)].fsprite = 30; /* used as both */
    CHECK(ed.sprite_fits(Layer::Floor, 10));
    CHECK_FALSE(ed.sprite_fits(Layer::Fsprite, 10));
    CHECK(ed.sprite_fits(Layer::Fsprite, 20));
    CHECK_FALSE(ed.sprite_fits(Layer::Floor, 20));
    CHECK(ed.sprite_fits(Layer::Floor, 30));
    CHECK(ed.sprite_fits(Layer::Fsprite, 30));
    CHECK(ed.sprite_fits(Layer::Floor, 40000)); /* nothing uses it yet: an import */
    CHECK(ed.sprite_fits(Layer::Fsprite, 40000));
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

TEST_CASE("zones: edit, add, delete, undo, and save writes the changed files and removes the old name")
{
    Scratch s("studio-test-save-zones");
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    REQUIRE_FALSE(map.zones.empty());
    fs::create_directories(s.dir / "zones");
    for (const auto &kv : map.zones) {
        std::ofstream(s.dir / "zones" / zone_file_name(kv.second)) << zone_toml(kv.second);
    }
    Editor ed(map);
    const int id = map.zones.begin()->first;
    Zone z = map.zones.begin()->second;
    const std::map<int, Zone> before = map.zones;

    CHECK_FALSE(ed.zones_changed());
    CHECK(ed.edit_zone(id, z, err)); /* no change: no step */
    CHECK_FALSE(ed.can_undo());
    z.name = "Renamed by a test";
    z.effects.clear();
    z.effects.push_back({ZE_FOG, 33});
    REQUIRE(ed.edit_zone(id, z, err));
    CHECK(map.zones[id].name == "Renamed by a test");
    CHECK(ed.zones_changed());
    CHECK(ed.dirty());
    CHECK(ed.undo());
    CHECK(map.zones == before);
    CHECK_FALSE(ed.zones_changed());
    CHECK(ed.redo());

    Zone nameless = z;

    nameless.name = "";
    CHECK_FALSE(ed.edit_zone(id, nameless, err)); /* the server would refuse the file */
    CHECK_FALSE(ed.edit_zone(0, z, err));

    const int fresh = ed.next_zone();
    Zone made;

    made.name = "Made by a test";
    REQUIRE(ed.edit_zone(fresh, made, err));
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(written == 2);
    CHECK_FALSE(ed.dirty());
    int files = 0;

    for (const auto &e : fs::directory_iterator(s.dir / "zones")) {
        files += e.path().extension() == ".toml";
    }
    CHECK(files == (int)map.zones.size()); /* the renamed zone's old file is gone */
    CHECK(fs::exists(s.dir / "zones" / zone_file_name(map.zones[fresh])));
    CHECK(fs::exists(s.dir / "zones" / zone_file_name(map.zones[id])));

    REQUIRE(ed.delete_zone(fresh, err));
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(files == (int)map.zones.size() + 1);
    CHECK_FALSE(fs::exists(s.dir / "zones" / zone_file_name(made)));
    CHECK_FALSE(ed.delete_zone(id, err)); /* painted on the map */
    CHECK(err.find("tiles") != std::string::npos);
}

TEST_CASE("go to: a tile by its numbers, areas, items and NPCs by name or number")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    std::vector<GotoHit> hits = goto_find(map, "808,791");

    REQUIRE(hits.size() == 1);
    CHECK(hits[0].kind == GotoHit::Kind::Tile);
    CHECK(hits[0].x == 808);
    CHECK(goto_find(map, "808 791").size() == 1);
    CHECK(goto_find(map, "5000,5").empty()); /* off the map: read as text, which nothing has */
    hits = goto_find(map, "fire in bowl");
    REQUIRE_FALSE(hits.empty());
    CHECK(hits[0].kind == GotoHit::Kind::Item);
    CHECK(map.items[(size_t)hits[0].index].x == hits[0].x);
    CHECK(goto_find(map, "3").front().label.find("3") != std::string::npos);
    CHECK(goto_find(map, "").empty());
    CHECK(goto_find(map, "e", 5).size() == 5); /* the limit */
    REQUIRE_FALSE(map.areas.empty());
    hits = goto_find(map, map.areas[0].name);
    REQUIRE_FALSE(hits.empty());
    CHECK(hits[0].kind == GotoHit::Kind::Area);
}

TEST_CASE("saving writes only the changed chunks, and loading them again gives the edit")
{
    Scratch s("studio-test-save");
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    fs::create_directories(s.dir / "map");
    for (int c : {0, 1}) { /* a copy of two chunk files */
        char name[32];

        snprintf(name, sizeof(name), "%02d-00.toml", c);
        fs::copy_file(fs::path(CONTENT) / "map" / name, s.dir / "map" / name);
    }
    const std::string before = slurp(s.dir / "map" / "01-00.toml");
    Editor ed(map);

    ed.brush.layer = Layer::Flags;
    ed.brush.flag_bit = 8;
    ed.paint_rect(3, 4, 5, 4);
    REQUIRE(ed.dirty_chunks() == 1);
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(written == 1);
    CHECK_FALSE(ed.dirty());
    CHECK(slurp(s.dir / "map" / "01-00.toml") == before); /* untouched */
    CHECK(slurp(s.dir / "map" / "00-00.toml") != slurp(fs::path(CONTENT) / "map" / "00-00.toml"));
    CHECK_FALSE(fs::exists(s.dir / "map" / "00-00.toml.tmp"));
    MapData again;

    REQUIRE(again.load(s.dir.string(), err));
    CHECK(again.at(3, 4).flags == (map.at(3, 4).flags));
    CHECK((again.at(5, 4).flags >> 8 & 1) == 1);
    CHECK((again.at(6, 4).flags >> 8 & 1) == (map.at(6, 4).flags >> 8 & 1));
}

TEST_CASE("saving a chunk that became empty removes its file")
{
    Scratch s("studio-test-empty");
    MapData map;
    std::string err;

    map.tiles[0].sprite = 5;
    Editor ed(map);

    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 5;
    ed.paint_rect(1, 0, 1, 0); /* dirty chunk 0 */
    int written;

    REQUIRE(ed.save(s.dir.string(), err, written));
    REQUIRE(fs::exists(s.dir / "map" / "00-00.toml"));
    ed.brush.sprite = 0;
    ed.paint_rect(0, 0, 1, 0);
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "map" / "00-00.toml"));
}

TEST_CASE("sprite usage lists the sprites by how often the map uses them")
{
    MapData map;

    map.tiles[0].sprite = 7;
    map.tiles[1].sprite = 7;
    map.tiles[2].sprite = 3;
    map.tiles[3].fsprite = 9;
    std::vector<SpriteUse> floors, fsprites;

    sprite_usage(map, floors, fsprites);
    REQUIRE(floors.size() == 2);
    CHECK(floors[0].sprite == 7);
    CHECK(floors[0].count == 2);
    CHECK(floors[1].sprite == 3);
    REQUIRE(fsprites.size() == 1);
    CHECK(fsprites[0].sprite == 9);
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

TEST_CASE("every item, item template and character template file is written back byte for byte")
{
    for (const char *folder : {"items", "item_templates", "char_templates"}) {
        int n = 0;

        for (const auto &e : fs::directory_iterator(fs::path(CONTENT) / folder)) {
            RecordFile rec;
            std::string err;

            REQUIRE(read_record(e.path().string(), rec, err));
            const std::string text = record_text(rec);

            if (text != slurp(e.path())) {
                FAIL_CHECK(e.path().string() << " is not written back as it was");
            }
            n++;
        }
        CHECK(n > 1000);
    }
}

TEST_CASE("the shared field lists know every key of every record file, in the files' order")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const Schema &s = map.item_schema;

    CHECK(s.index_of("used") < s.index_of("name"));
    CHECK(s.index_of("name") < s.index_of("x"));
    CHECK(s.index_of("x") < s.index_of("y"));
    CHECK(s.index_of("y") < s.index_of("sprite"));
    int wrong = 0, unknown = 0;
    const auto check = [&](const Schema &schema, const TomlTable &table) {
        TomlTable sorted = table;

        schema.sort(sorted);
        for (size_t i = 0; i < sorted.size(); i++) {
            wrong += sorted[i].first != table[i].first;
            unknown += schema.index_of(table[i].first) < 0;
        }
    };

    for (const PlacedItem &it : map.items) {
        check(s, it.table);
    }
    for (const ItemTemplate &it : map.item_templates) {
        check(s, it.table);
    }
    for (const Npc &n : map.npcs) {
        check(map.npc_schema, n.table);
    }
    CHECK(wrong == 0);
    CHECK(unknown == 0);
    CHECK(s.zero_for("sprite").type == TomlValue::Type::array);
    CHECK(s.zero_for("sprite").array.size() == 2);
    CHECK(s.zero_for("name").type == TomlValue::Type::string);
    CHECK(s.zero_for("x").type == TomlValue::Type::integer);
}

TEST_CASE("the file name part of a record's name follows the server's rule")
{
    CHECK(record_slug("Fire in Bowl") == "fire-in-bowl");
    CHECK(record_slug("  Black Stronghold (iron) Door!! ") == "black-stronghold-iron-door");
    CHECK(record_slug("") == "unnamed");
    CHECK(record_slug("\xe4\xf6") == "unnamed");
    CHECK(record_slug("abcdefghijklmnopqrstuvwxyz0123456789").size() == 30);
}

namespace {

/* the index of the placed item with this number */
int item_index(const MapData &map, int number)
{
    for (size_t i = 0; i < map.items.size(); i++) {
        if (map.items[i].number == number) {
            return (int)i;
        }
    }
    return -1;
}

/* a free tile with a tile next to it that is free as well */
bool free_tile(const MapData &map, int x, int y)
{
    return MapData::inside(x, y) && map.item_at(x, y) < 0;
}

} // namespace

TEST_CASE("items: move to a free tile, undo and redo")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int fire = item_index(map, 3); /* Fire in Bowl at 808,791 */

    REQUIRE(fire >= 0);
    REQUIRE(free_tile(map, 809, 791));
    REQUIRE(ed.move_item(fire, 809, 791, err));
    CHECK(map.items[(size_t)fire].x == 809);
    CHECK(table_int(map.items[(size_t)fire].table, "x") == 809);
    CHECK(map.item_at(808, 791) < 0);
    CHECK(map.item_at(809, 791) == fire);
    CHECK(ed.dirty_item_files() == 1);
    CHECK(ed.undo());
    CHECK(map.item_at(808, 791) == fire);
    CHECK(map.item_at(809, 791) < 0);
    CHECK(map.items[(size_t)fire].x == 808);
    CHECK(ed.redo());
    CHECK(map.item_at(809, 791) == fire);
}

TEST_CASE("items: a move to an occupied tile, tile 0,0 or off the map is refused and changes nothing")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int fire = item_index(map, 3);
    const int other = map.item_at(map.items[(size_t)fire].x, map.items[(size_t)fire].y);

    CHECK(other == fire);
    const int neighbour = [&]() {
        for (size_t i = 0; i < map.items.size(); i++) {
            if ((int)i != fire) {
                return (int)i;
            }
        }
        return -1;
    }();

    CHECK_FALSE(ed.move_item(fire, map.items[(size_t)neighbour].x, map.items[(size_t)neighbour].y, err));
    CHECK(err.find("another item") != std::string::npos);
    CHECK_FALSE(ed.move_item(fire, 0, 0, err));
    CHECK_FALSE(ed.move_item(fire, 1024, 5, err));
    CHECK_FALSE(ed.move_item(fire, -1, 5, err));
    CHECK(map.items[(size_t)fire].x == 808);
    CHECK_FALSE(ed.dirty());
    CHECK_FALSE(ed.can_undo());
}

TEST_CASE("items: delete and undo")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int fire = item_index(map, 3);

    REQUIRE(ed.delete_item(fire));
    CHECK(map.item_at(808, 791) < 0);
    CHECK(map.items[(size_t)fire].deleted);
    CHECK_FALSE(ed.delete_item(fire));
    CHECK(ed.undo());
    CHECK(map.item_at(808, 791) == fire);
    CHECK_FALSE(map.items[(size_t)fire].deleted);
}

TEST_CASE("items: a duplicate gets the next number, a free tile near the original and the same fields")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int fire = item_index(map, 3);
    int top = 0;

    for (const PlacedItem &it : map.items) {
        top = std::max(top, it.number);
    }
    const size_t before = map.items.size();
    const int copy = ed.duplicate_item(fire, err);

    REQUIRE(copy >= 0);
    CHECK(map.items.size() == before + 1);
    const PlacedItem &c = map.items[(size_t)copy];

    CHECK(c.number == top + 1);
    CHECK(c.name == "Fire in Bowl");
    CHECK(c.sprite == 16510);
    CHECK(std::abs(c.x - 808) <= 1);
    CHECK(std::abs(c.y - 791) <= 1);
    const bool moved = c.x != 808 || c.y != 791;

    CHECK(moved);
    CHECK(map.item_at(c.x, c.y) == copy);
    CHECK(map.item_at(808, 791) == fire);
    CHECK(c.file.empty());
    CHECK(ed.undo());
    CHECK(map.item_at(c.x, c.y) < 0);
    CHECK(ed.redo());
    CHECK(map.item_at(c.x, c.y) == copy);
}

TEST_CASE("items: a new or duplicated one never takes the number of an item that lies about and is not loaded")
{
    Scratch s("studio-test-duplicate-number");

    fs::create_directories(s.dir / "items");
    fs::create_directories(s.dir / "item_templates");
    s.write("item_templates/0007-table.toml", "used = 1\nname = \"Table\"\n");
    s.write("items/000003-chair.toml", "used = 1\nname = \"Chair\"\nx = 10\ny = 10\n");
    s.write("items/000004-coin.toml",
            "used = 1\nname = \"Coin\"\nflags = " + std::to_string(IF_TAKE_BIT) + "\nx = 3\ny = 4\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), err));
    Editor ed(map);
    const int made = ed.duplicate_item(0, err);

    REQUIRE(made >= 0);
    CHECK(map.items[(size_t)made].number == 5);
    ed.undo(); /* (a number taken back is not given out again: its place in the list stays) */
    const int placed = ed.add_item(0, 20, 20, err);

    REQUIRE(placed >= 0);
    CHECK(map.items[(size_t)placed].number == 6);
}

TEST_CASE("items: a new item from a template carries the template's fields and its number as temp")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int t = -1;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        if (map.item_templates[i].number == 741) { /* the fire in a bowl's template */
            t = (int)i;
        }
    }
    REQUIRE(t >= 0);
    REQUIRE(free_tile(map, 700, 700));
    const int n = ed.add_item(t, 700, 700, err);

    REQUIRE(n >= 0);
    const PlacedItem &it = map.items[(size_t)n];

    CHECK(table_int(it.table, "temp") == 741);
    CHECK(it.x == 700);
    CHECK(it.y == 700);
    CHECK(it.name == map.item_templates[(size_t)t].name);
    CHECK(table_int(it.table, "used") == 1);
    CHECK(map.item_at(700, 700) == n);
    CHECK(ed.add_item(t, 700, 700, err) == -1); /* the tile is taken now */
    CHECK(ed.add_item(-1, 701, 700, err) == -1);
    CHECK(ed.undo());
    CHECK(map.item_at(700, 700) < 0);
}

TEST_CASE("item templates: a new one is a copy without a place, an edit leaves placed items alone, undo and save")
{
    Scratch s("studio-test-save-item-templates");
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int sign = -1, top = 0;

    for (size_t i = 0; i < map.item_templates.size(); i++) {
        top = std::max(top, map.item_templates[i].number);
        if (map.item_templates[i].number == 163) {
            sign = (int)i;
        }
    }
    REQUIRE(sign >= 0);
    const size_t count = map.item_templates.size();
    TomlTable fields = map.item_templates[(size_t)sign].table;

    table_set(fields, "name", string_value("Blank sign"));
    table_set(fields, "description", string_value(""));
    const int made = ed.add_item_template(fields, err);

    REQUIRE(made >= 0);
    CHECK(map.item_templates.size() == count + 1);
    CHECK(map.item_templates[(size_t)made].number == top + 1);
    CHECK(map.item_templates[(size_t)made].name == "Blank sign");
    CHECK(toml_find(map.item_templates[(size_t)made].table, "x") == nullptr);
    CHECK(ed.dirty());

    /* a sign placed from the new template carries its own copy of the fields */
    int tile_x = 0, tile_y = 0;

    for (int y = 1; y < MAP_SIZE && !tile_x; y++) {
        std::string ignored;

        if (ed.can_place(-1, 5, y, ignored)) {
            tile_x = 5;
            tile_y = y;
        }
    }
    REQUIRE(tile_x > 0);
    const int placed = ed.add_item(made, tile_x, tile_y, err);

    REQUIRE(placed >= 0);
    TomlTable edited = map.item_templates[(size_t)made].table;

    table_set(edited, "description", string_value("changed later"));
    REQUIRE(ed.replace_item_template(made, edited, err));
    CHECK(table_string(map.items[(size_t)placed].table, "description").empty());
    CHECK(table_string(map.item_templates[(size_t)made].table, "description") == "changed later");

    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK_FALSE(ed.dirty());
    char file[64];

    snprintf(file, sizeof(file), "%04d-blank-sign.toml", top + 1);
    REQUIRE(fs::exists(s.dir / "item_templates" / file));
    std::ifstream in(s.dir / "item_templates" / file);
    std::stringstream buffer;

    buffer << in.rdbuf();
    const std::string text = buffer.str();

    CHECK(text.find("changed later") != std::string::npos);
    const bool has_comment = text.rfind("# item template ", 0) == 0;

    CHECK(has_comment);

    CHECK(ed.undo()); /* the template edit, then the placed item */
    CHECK(ed.undo());
    CHECK(table_string(map.item_templates[(size_t)made].table, "description").empty());
    CHECK(ed.undo());
    CHECK(map.item_templates[(size_t)made].deleted);
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "item_templates" / file));
}

TEST_CASE("items: the form's fields replace the item's, keeping the field order")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int fire = item_index(map, 3);
    TomlTable fields = map.items[(size_t)fire].table;

    table_set(fields, "name", string_value("Big Fire"));
    TomlValue sprite = map.item_schema.zero_for("sprite");

    sprite.array[0].integer = 123;
    table_set(fields, "sprite", sprite);
    table_set(fields, "value", int_value(55)); /* a field the item did not have */
    REQUIRE(ed.replace_item(fire, fields, err));
    const PlacedItem &it = map.items[(size_t)fire];

    CHECK(it.name == "Big Fire");
    CHECK(it.sprite == 123);
    CHECK(table_int(it.table, "value") == 55);
    CHECK(map.item_schema.index_of(it.table[3].first) <= map.item_schema.index_of(it.table[4].first));
    for (size_t i = 1; i < it.table.size(); i++) { /* in the field order */
        CHECK(map.item_schema.index_of(it.table[i - 1].first) < map.item_schema.index_of(it.table[i].first));
    }
    CHECK(ed.undo());
    CHECK(map.items[(size_t)fire].name == "Fire in Bowl");
    CHECK(table_find(map.items[(size_t)fire].table, "value") == nullptr);
    /* refused */
    TomlTable bad = map.items[(size_t)fire].table;

    table_set(bad, "used", int_value(0));
    CHECK_FALSE(ed.replace_item(fire, bad, err));
    bad = map.items[(size_t)fire].table;
    table_set(bad, "x", int_value(5000));
    CHECK_FALSE(ed.replace_item(fire, bad, err));
    /* the same fields again: nothing to undo */
    const bool had = ed.can_undo();

    CHECK(ed.replace_item(fire, map.items[(size_t)fire].table, err));
    CHECK(ed.can_undo() == had);
}

TEST_CASE("items: saving writes, renames and removes the item files and nothing else")
{
    Scratch s("studio-test-save-items");
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    fs::create_directories(s.dir / "items");
    fs::create_directories(s.dir / "map");
    for (const char *f : {"000003-fire-in-bowl.toml", "000007-invisible.toml"}) {
        fs::copy_file(fs::path(CONTENT) / "items" / f, s.dir / "items" / f);
    }
    const std::string untouched = slurp(s.dir / "items" / "000007-invisible.toml");
    Editor ed(map);
    const int fire = item_index(map, 3);
    TomlTable fields = map.items[(size_t)fire].table;

    table_set(fields, "name", string_value("Big Fire!"));
    REQUIRE(ed.replace_item(fire, fields, err));
    REQUIRE(ed.move_item(fire, 809, 791, err));
    const int copy = ed.duplicate_item(fire, err);

    REQUIRE(copy >= 0);
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(written == 2);
    CHECK_FALSE(ed.dirty());
    CHECK_FALSE(fs::exists(s.dir / "items" / "000003-fire-in-bowl.toml")); /* renamed */
    REQUIRE(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
    const std::string text = slurp(s.dir / "items" / "000003-big-fire.toml");

    CHECK(text.rfind("# item 3 at 809,791\n", 0) == 0);
    CHECK(text.find("name                = \"Big Fire!\"") != std::string::npos);
    CHECK(text.find("x                   = 809") != std::string::npos);
    CHECK(fs::exists(s.dir / "items" /
                     (std::string("0") + std::to_string(map.items[(size_t)copy].number) + "-big-fire.toml")));
    CHECK(slurp(s.dir / "items" / "000007-invisible.toml") == untouched);
    /* the folder loads again, with the edits */
    MapData again;

    REQUIRE(again.load(s.dir.string(), err));
    CHECK(again.items.size() == 3);
    CHECK(again.item_at(809, 791) >= 0);
    /* deleting removes the file */
    REQUIRE(ed.delete_item(fire));
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
    CHECK(ed.undo()); /* the delete comes back and is written again */
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(fs::exists(s.dir / "items" / "000003-big-fire.toml"));
}

TEST_CASE("the flag tables come from Common/flags.h: names, unique bits, a colour for every map flag")
{
    uint64_t seen = 0;

    for (const NamedFlag &f : item_flag_table()) {
        const bool taken = seen >> f.bit & 1;

        CHECK_FALSE(taken);
        seen |= 1ull << f.bit;
    }
    CHECK(item_flag_table().size() == 40);
    CHECK(char_flag_table().size() == 47);
    const uint64_t extra = 1ull << 50;

    CHECK(unnamed_flags(item_flag_table(), 1ull << 3 | extra) == extra);
    for (const FlagInfo &f : map_flag_table()) {
        INFO(f.name);
        const bool coloured = f.r != 200 || f.g != 200 || f.b != 200;

        CHECK(coloured);
    }
}

TEST_CASE("walls are the objects that block sight, trees stay")
{
    CHECK(is_wall(1156, 3));
    CHECK(is_wall(1156, 2));
    CHECK_FALSE(is_wall(1156, 1)); /* blocks only walking: a fence, a rock */
    CHECK_FALSE(is_wall(320, 3));  /* a palm */
    CHECK_FALSE(is_wall(0, 3));
    /* Hide walls draws the trees low too: the game draws every object as its sprite + 1 */
    CHECK(hides_with_walls(1156, 3));
    CHECK(hides_with_walls(1116, 0));
    CHECK(hides_with_walls(320, 3));
    CHECK_FALSE(hides_with_walls(1156, 1));
    CHECK_FALSE(hides_with_walls(0, 3));
}

TEST_CASE("area names at a tile, the smallest area first")
{
    const std::vector<Area> areas = default_areas();

    CHECK(area_names_at(areas, 500, 510) == "Temple of Skua, Aston");
    CHECK(area_names_at(areas, 0, 1000).empty());
    /* a click inside chooses the smallest area there */
    const int inside = area_index_at(areas, 500, 510);

    REQUIRE(inside >= 0);
    CHECK(areas[(size_t)inside].name == "Temple of Skua");
    CHECK(area_index_at(areas, 0, 1000) == -1);
}

TEST_CASE("the NPCs are the character templates that stand on the map")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    REQUIRE(map.npcs.size() > 1000);
    const int n = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(n >= 0);
    CHECK(map.npcs[(size_t)n].name == "Geoffrey");
    CHECK(map.npcs[(size_t)n].sprite == 2000);
    CHECK(idle_sprite_offset(3) == 0);  /* up */
    CHECK(idle_sprite_offset(4) == 8);  /* down */
    CHECK(idle_sprite_offset(1) == 24); /* right */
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
    CHECK(lm.at(100, 112) == 0); /* beyond LIGHT_DIST (and outside the rectangle) */
}

TEST_CASE("every NPC's file name follows its number and name")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    for (const Npc &n : map.npcs) {
        char num[16];

        snprintf(num, sizeof(num), "%04d-", n.number);
        INFO(n.file);
        CHECK(n.file == std::string(num) + record_slug(n.name) + ".toml");
    }
}

TEST_CASE("an NPC moves, is edited and saved with undo")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int n = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(n >= 0);
    const std::string file = map.npcs[(size_t)n].file;

    CHECK(ed.move_npc(n, 549, 501, err));
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == -1);
    CHECK(map.npc_at[(size_t)549 + (size_t)501 * MAP_SIZE] == n);
    CHECK(map.npcs[(size_t)n].y == 501);
    CHECK(ed.undo());
    CHECK(map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE] == n);
    CHECK(ed.redo());

    TomlTable fields = map.npcs[(size_t)n].table;

    table_set(fields, "name", string_value("Geoffrey the Bold"));
    REQUIRE(ed.replace_npc(n, fields, err));
    CHECK(ed.dirty_npc_files() == 1);
    Scratch s("studio_npc_save");
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    const std::string name = "0005-geoffrey-the-bold.toml";
    const std::string text = slurp(s.dir / "char_templates" / name);

    CHECK(text.rfind("# character template 5\n", 0) == 0);
    CHECK(text.find("name                = \"Geoffrey the Bold\"") != std::string::npos);
    CHECK(text.find("y                   = 501") != std::string::npos);
    CHECK(map.npcs[(size_t)n].file == name);
    /* another NPC's tile is refused */
    int other = 0;

    while (other == n || !map.npcs[(size_t)other].on_map()) {
        other++;
    }
    CHECK_FALSE(ed.move_npc(n, map.npcs[(size_t)other].x, map.npcs[(size_t)other].y, err));
}

TEST_CASE("several NPCs get the fields set at once, in one undo step, and keep their other values")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    std::vector<int> some;

    for (size_t i = 0; i < map.npcs.size() && some.size() < 3; i++) {
        if (map.npcs[i].on_map() && !map.npcs[i].deleted) {
            some.push_back((int)i);
        }
    }
    REQUIRE(some.size() == 3);
    std::vector<TomlTable> before;
    std::vector<std::string> names;

    for (int i : some) {
        before.push_back(map.npcs[(size_t)i].table);
        names.push_back(map.npcs[(size_t)i].name);
    }
    TomlTable set;

    table_set(set, "alpha", int_value(100));
    REQUIRE(ed.set_npc_fields(some, set, err));
    for (size_t k = 0; k < some.size(); k++) {
        const Npc &n = map.npcs[(size_t)some[k]];

        CHECK(table_int(n.table, "alpha") == 100);
        CHECK(n.name == names[k]); /* everything else stays each NPC's own */
        CHECK(n.x == table_int(before[k], "x"));
    }
    CHECK(ed.undo()); /* one step for all three */
    for (size_t k = 0; k < some.size(); k++) {
        CHECK(table_int(map.npcs[(size_t)some[k]].table, "alpha") == table_int(before[k], "alpha"));
    }
}

TEST_CASE("moving a selection takes only the chosen part of each tile: the wall or the floor, not both")
{
    MapData map;
    std::string load_err;

    REQUIRE(map.load(CONTENT, load_err));
    Editor ed(map);
    Tile &a = map.tiles[(size_t)(10 + 10 * MAP_SIZE)];

    a.sprite = 11;
    a.fsprite = 22;
    a.flags = 3 | 8; /* blocks the way and the sight, and one more flag that is not the wall's */
    a.zone = 4;
    map.tiles[(size_t)(11 + 10 * MAP_SIZE)].sprite = 99; /* the floor the wall moves onto */
    Selection sel;

    sel.tiles.insert(10 + 10 * MAP_SIZE);
    SelectMask mask;

    mask.items = mask.npcs = false;
    mask.parts = PART_FSPRITE;
    std::string err;

    REQUIRE(ed.move_selection(sel, 1, 0, err, mask));
    const Tile &from = map.at(10, 10), &to = map.at(11, 10);

    CHECK(from.fsprite == 0);
    CHECK(from.sprite == 11); /* the floor stays */
    CHECK(from.flags == 8);   /* the wall's blocking flags go with it, the other flag stays */
    CHECK(from.zone == 4);
    CHECK(to.fsprite == 22);
    CHECK(to.sprite == 99); /* the floor it landed on stays */
    CHECK((to.flags & 3) == 3);
    CHECK(ed.undo());
    CHECK(map.at(10, 10).fsprite == 22);
    CHECK(map.at(11, 10).fsprite == 0);
    /* the floor alone */
    mask.parts = PART_FLOOR;
    REQUIRE(ed.move_selection(sel, 1, 0, err, mask));
    CHECK(map.at(10, 10).sprite == 0);
    CHECK(map.at(10, 10).fsprite == 22);
    CHECK(map.at(11, 10).sprite == 11);
}

TEST_CASE("moving a selection of only items and NPCs carries just those, in one step")
{
    MapData map;
    std::string load_err, err;

    REQUIRE(map.load(CONTENT, load_err));
    Editor ed(map);
    int item = -1, npc = -1;

    for (size_t i = 0; i < map.items.size() && item < 0; i++) {
        const PlacedItem &p = map.items[i];

        if (!p.deleted && p.x > 0 && p.x < MAP_SIZE - 3 && ed.can_place((int)i, p.x + 2, p.y, err)) {
            item = (int)i;
        }
    }
    for (size_t i = 0; i < map.npcs.size() && npc < 0; i++) {
        const Npc &n = map.npcs[i];

        if (n.on_map() && n.x < MAP_SIZE - 3 && ed.can_place_npc((int)i, n.x + 2, n.y, err)) {
            npc = (int)i;
        }
    }
    REQUIRE(item >= 0);
    REQUIRE(npc >= 0);
    const int ix = map.items[(size_t)item].x, iy = map.items[(size_t)item].y;
    const int nx = map.npcs[(size_t)npc].x, ny = map.npcs[(size_t)npc].y;
    const int floor_i = map.at(ix, iy).sprite, floor_n = map.at(nx, ny).sprite;
    Selection sel;
    SelectMask mask;

    sel.items.insert(item);
    sel.npcs.insert(npc);
    REQUIRE(ed.move_selection(sel, 2, 0, err, mask));
    CHECK(map.item_at(ix, iy) < 0);
    CHECK(map.item_at(ix + 2, iy) >= 0);
    CHECK(map.npcs[(size_t)npc].x == nx + 2);
    CHECK(map.npcs[(size_t)npc].y == ny);
    CHECK(map.at(ix, iy).sprite == floor_i); /* the floors stay where they were */
    CHECK(map.at(nx, ny).sprite == floor_n);
    CHECK(ed.undo()); /* one step for both */
    CHECK(map.item_at(ix, iy) >= 0);
    CHECK(map.npcs[(size_t)npc].x == nx);
}

TEST_CASE("a rectangle with only fsprite checked takes just the tiles that have one")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);

    map.tiles[(size_t)(20 + 20 * MAP_SIZE)].fsprite = 0;
    map.tiles[(size_t)(21 + 20 * MAP_SIZE)].fsprite = 77;
    SelectMask mask;

    mask.items = mask.npcs = false;
    mask.parts = PART_FSPRITE;
    Selection s = ed.select_rect(20, 20, 21, 20, mask);

    CHECK(s.tiles.size() == 1);
    CHECK(s.tiles.count(21 + 20 * MAP_SIZE) == 1);
    mask.parts = PART_FLOOR | PART_FSPRITE; /* both checked: every tile */
    CHECK(ed.select_rect(20, 20, 21, 20, mask).tiles.size() == 2);
    mask.parts = PART_FLOOR;
    CHECK(ed.select_rect(20, 20, 21, 20, mask).tiles.size() == 2);
}

TEST_CASE("a rectangle is copied, cut, pasted and moved, each one undo step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const auto snapshot = [&] {
        std::string s;

        for (int y = 495; y < 535; y++) {
            for (int x = 485; x < 530; x++) {
                const Tile &t = map.at(x, y);

                s += std::to_string(t.sprite) + "," + std::to_string(t.fsprite) + "," + std::to_string(t.flags) + ";";
                s += std::to_string(map.item_at(x, y)) + ":" +
                     std::to_string(map.npc_at[(size_t)x + (size_t)y * MAP_SIZE]) + " ";
            }
        }
        return s;
    };
    const std::string before = snapshot();
    const Clip copy = ed.copy(491, 504, 520, 520); /* the Temple of Skua */

    CHECK(copy.w == 30);
    CHECK(copy.h == 17);
    CHECK(copy.tiles.size() == 30 * 17);
    CHECK(copy.items.size() > 10);
    CHECK(snapshot() == before); /* copying changes nothing */
    CHECK_FALSE(ed.dirty());

    const Clip cut = ed.cut(491, 504, 520, 520);

    CHECK(map.at(500, 510).sprite == 0);
    CHECK(map.item_at(500, 510) == -1);
    CHECK(cut.items.size() == copy.items.size());
    CHECK(ed.undo());
    CHECK(snapshot() == before);

    /* pasting the copy elsewhere makes new items; the NPCs of a copy stay where they were */
    const size_t items_before = map.items.size();

    REQUIRE(ed.paste(copy, 485, 525, err));
    CHECK(map.at(485, 525).sprite == copy.tiles[0].sprite);
    CHECK(map.items.size() == items_before + copy.items.size());
    CHECK(ed.undo());
    CHECK(map.at(485, 525).sprite != copy.tiles[0].sprite);

    /* a move is one step and keeps the NPCs */
    REQUIRE(ed.move_region(491, 504, 520, 520, 491, 524, err));
    CHECK(map.at(491, 524).sprite == copy.tiles[0].sprite);
    CHECK(map.at(500, 510).sprite == 0);
    for (const Clip::ClipNpc &n : copy.npcs) {
        CHECK(map.npcs[(size_t)n.index].x == 491 + n.dx);
        CHECK(map.npcs[(size_t)n.index].y == 524 + n.dy);
    }
    CHECK(ed.undo());
    CHECK(snapshot() == before);

    /* a selection of two neighbouring tiles moves one step along, even onto each other's old place; one undo */
    Selection two;
    const Tile first = map.at(500, 510), second = map.at(501, 510);

    two.tiles = {500 + 510 * MAP_SIZE, 501 + 510 * MAP_SIZE};
    SelectMask tiles_only;

    tiles_only.items = tiles_only.npcs = false;
    REQUIRE(ed.move_selection(two, 1, 0, err, tiles_only));
    CHECK(map.at(501, 510).sprite == first.sprite);
    CHECK(map.at(502, 510).sprite == second.sprite);
    CHECK(ed.undo());
    CHECK(snapshot() == before);
    CHECK_FALSE(ed.move_selection(two, MAP_SIZE, 0, err, tiles_only)); /* off the map: refused, nothing changed */
    CHECK(snapshot() == before);
}

TEST_CASE("sprites are told apart: world sprites in use, interface sprites, character sheets")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    SpriteKinds kinds;

    kinds.build(map);
    CHECK(kinds.of(1158) == SpriteKind::Used);     /* a floor of Aston */
    CHECK(kinds.of(1156) == SpriteKind::Used);     /* a wall */
    CHECK(kinds.of(16510) == SpriteKind::Used);    /* the fire in a bowl: an item */
    CHECK(kinds.of(5) == SpriteKind::Interface);   /* a cursor */
    CHECK(kinds.of(410) == SpriteKind::Interface); /* a rank badge */
    CHECK(kinds.of(2000) == SpriteKind::Character);
    CHECK(kinds.of(2000 + 800) == SpriteKind::Character);
    CHECK(kinds.of(936) == SpriteKind::Used);                      /* an arch of the walls: not an interface picture */
    CHECK(kinds.of(FIRST_NEW_SPRITE + 1000) == SpriteKind::Spare); /* past any art added with Studio */
    CHECK(kinds.of(FIRST_NEW_SPRITE - 1) == SpriteKind::Interface);
    SpriteFiles files;

    REQUIRE(files.scan(GFX, err));
    const std::vector<int> used = kinds.used(files.all()), items = kinds.usable(files.all()),
                           every = kinds.not_character(files.all());

    CHECK(used.size() > 800);
    CHECK(used.size() < 3000); /* not the 14,000 files */
    CHECK(items.size() >= used.size());
    CHECK(every.size() > items.size()); /* the interface pictures and the unused ones */
    CHECK(every.size() < files.all().size());
}

TEST_CASE("a new NPC is made from a template: next number, respawning where it is put, saved, undone")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int plain = -1; /* a template that does not stand on the map */

    for (size_t i = 0; i < map.npcs.size() && plain < 0; i++) {
        if (!map.npcs[i].on_map() && map.npcs[i].x == 0 && map.npcs[i].sprite) {
            plain = (int)i;
        }
    }
    REQUIRE(plain >= 0);
    int top = 0;

    for (const Npc &n : map.npcs) {
        top = std::max(top, n.number);
    }
    const size_t before = map.npcs.size();
    const int made = ed.add_npc(plain, 560, 560, err);

    REQUIRE(made >= 0);
    const Npc &n = map.npcs[(size_t)made];

    CHECK(n.number == top + 1);
    CHECK(n.on_map());
    CHECK(n.x == 560);
    CHECK((n.flags() & 16) != 0); /* RESPAWN: the server makes the character there */
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == made);
    CHECK(n.name == map.npcs[(size_t)plain].name);
    std::string refused;

    CHECK(ed.add_npc(plain, 560, 560, refused) < 0); /* the tile is taken */
    CHECK_FALSE(refused.empty());
    Scratch s("studio_npc_new");
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    const std::string file = content_file_name(4, top + 1, n.name);

    CHECK(slurp(s.dir / "char_templates" / file).rfind("# character template " + std::to_string(top + 1) + "\n", 0) ==
          0);
    CHECK(ed.undo());
    CHECK(map.npc_at[(size_t)560 + (size_t)560 * MAP_SIZE] == -1);
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "char_templates" / file));
    CHECK(map.npcs.size() == before + 1); /* the placeholder stays so indices stay */

    /* taking an NPC off the map takes its respawn away: the server must not respawn it at 0,0 */
    const int geoffrey = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(geoffrey >= 0);
    REQUIRE(ed.move_npc(geoffrey, 0, 0, err));
    CHECK_FALSE(map.npcs[(size_t)geoffrey].on_map());
    CHECK((map.npcs[(size_t)geoffrey].flags() & 16) == 0);
    CHECK(ed.undo());
    CHECK((map.npcs[(size_t)geoffrey].flags() & 16) != 0);
}

TEST_CASE("copying a rectangle pastes NPCs as new NPCs; cutting moves the same ones")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const Clip copy = ed.copy(540, 495, 560, 510);

    REQUIRE_FALSE(copy.npcs.empty());
    size_t live = 0;

    for (const Npc &n : map.npcs) {
        live += n.on_map();
    }
    REQUIRE(ed.paste(copy, 700, 700, err));
    size_t after = 0;

    for (const Npc &n : map.npcs) {
        after += n.on_map();
    }
    CHECK(after == live + copy.npcs.size());
    CHECK(ed.undo());
    const Clip cut = ed.cut(540, 495, 560, 510);

    CHECK(cut.npcs.size() == copy.npcs.size());
    CHECK(map.npc_at[(size_t)(540 + copy.npcs[0].dx) + (size_t)(495 + copy.npcs[0].dy) * MAP_SIZE] == -1);
    REQUIRE(ed.paste(cut, 700, 700, err));
    size_t again = 0;

    for (const Npc &n : map.npcs) {
        again += n.on_map();
    }
    CHECK(again == live); /* the same NPCs, moved */
    CHECK(char_flag_table().size() > 4);
    bool respawn = false;

    for (const NamedFlag &f : char_flag_table()) {
        respawn = respawn || (std::string(f.name) == "RESPAWN" && f.bit == 4);
    }
    CHECK(respawn); /* Npc::CF_RESPAWN_BIT is the shared list's RESPAWN */
}

static std::string record_error(const std::string &text, const RecordField *fs, size_t n)
{
    TomlTable t;
    std::string err;

    REQUIRE(toml_parse(text, t, err));
    return check_record(t, fs, n, err) ? "" : err;
}

TEST_CASE("the server's rules for a record file")
{
    const RecordField *c = character_record, *i = item_record;
    const size_t nc = std::size(character_record), ni = std::size(item_record);

    CHECK(record_error("used = 1\nname = \"Bob\"\n", c, nc) == "");
    CHECK(record_error("nonsense = 1\n", c, nc) == "unknown key nonsense");
    CHECK(record_error("sprite = \"x\"\n", c, nc) == "sprite: expected a number");
    CHECK(record_error("attrib = [1, 2]\n", c, nc) == "attrib: expected 25 numbers");
    CHECK(record_error("name = \"" + std::string(41, 'a') + "\"\n", c, nc) ==
          "name: expected a string of at most 40 bytes");
    CHECK(record_error("name = \"Bob\"\nname_tail = \"aaa\"\n", c, nc) ==
          "name_tail: the bytes after a text's end are not kept any more: remove the key");
    CHECK(record_error("used = 2\n", i, ni) == "");
    /* what is kept out of the content: a flag no list names, a text with something after its end */
    CHECK(record_error("flags = 4\n", c, nc) == "");
    CHECK(record_error("flags = " + std::to_string(1ull << 50) + "\n", c, nc) ==
          "flags: bits that have no name are set (" + std::to_string(1ull << 50) + ")");
    CHECK(record_error("flags = " + std::to_string(1ull << 60) + "\n", i, ni) ==
          "flags: bits that have no name are set (" + std::to_string(1ull << 60) + ")");
    CHECK(record_error("name = \"Bob\\u0000Alice\"\n", c, nc) ==
          "name: a text ends at its first NUL, nothing may follow");
    CHECK(record_error("player_afk_text = \"Hi\\u0000junk\"\n", c, nc) ==
          "player_afk_text: a text ends at its first NUL, nothing may follow");
    CHECK(record_error("player_afk_text = \"Hi\"\n", c, nc) == "");
}

TEST_CASE("a chunk must hold the three layers and no other key")
{
    Scratch s("studio-test-chunk-keys");
    std::string err;
    std::vector<ChunkTile> tiles;
    TomlTable t;

    REQUIRE(toml_parse(layer("sprite", 1) + layer("flags", 2), t, err));
    CHECK_FALSE(chunk_from_toml(t, tiles, err));
    CHECK(err == "fsprite: expected 32 rows of 32 numbers");
    REQUIRE(toml_parse(layer("sprite", 1) + layer("fsprite", 0) + layer("flags", 2) + "extra = 1\n", t, err));
    CHECK_FALSE(chunk_from_toml(t, tiles, err));
    CHECK(err == "only sprite, fsprite, flags and zone");
    REQUIRE(toml_parse(layer("sprite", 1) + layer("fsprite", 0) + layer("flags", 1 << 20), t, err));
    CHECK_FALSE(chunk_from_toml(t, tiles, err));
    CHECK(err == "flags: tile 0: bits that have no name are set");
    int cx = 0, cy = 0;
    CHECK(parse_chunk_name("07-31.toml", cx, cy));
    CHECK(cx == 7);
    CHECK(cy == 31);
    CHECK_FALSE(parse_chunk_name("32-00.toml", cx, cy));
}

TEST_CASE("a zone file reads into a zone and writes back byte for byte")
{
    int seen = 0;

    for (const auto &e : fs::directory_iterator(fs::path(CONTENT) / "zones")) {
        std::ifstream in(e.path(), std::ios::binary);
        std::stringstream ss;
        TomlTable t;
        std::string err;
        Zone z;
        int id = 0;

        ss << in.rdbuf();
        sscanf(e.path().filename().c_str(), "%d", &id);
        REQUIRE(toml_parse(ss.str(), t, err));
        REQUIRE(zone_from_toml(t, id, z, err));
        CHECK(zone_toml(z) == ss.str());
        CHECK(zone_file_name(z) == e.path().filename().string());
        seen++;
    }
    CHECK(seen >= 2);

    TomlTable bad;
    Zone z;
    std::string err;

    REQUIRE(toml_parse("name = \"x\"\neffects = [[\"hail\", 5]]\n", bad, err));
    CHECK_FALSE(zone_from_toml(bad, 3, z, err));
    CHECK(err == "effects: each is [\"kind\", strength] with a known kind (fog, clouds, rain, snow, ash, dust)");
    REQUIRE(toml_parse("name = \"x\"\nindoors = 1\n", bad, err));
    REQUIRE(zone_from_toml(bad, 3, z, err));
    CHECK(z.indoors);
    CHECK(zone_toml(z).find("indoors = 1\n") != std::string::npos);
    REQUIRE(toml_parse("name = \"x\"\nindoors = 2\n", bad, err));
    CHECK_FALSE(zone_from_toml(bad, 3, z, err));
    CHECK(err == "indoors: 0 or 1");
    CHECK_FALSE(zone_from_toml(bad, 0, z, err));
    CHECK(err == "number out of range (1..65535)");
}

TEST_CASE("the recipe files read into books and write back byte for byte")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    CHECK(map.recipes.potion.rows.size() > 0);
    CHECK(map.recipes.soulstone_equipment.size() > 0);

    std::map<int, std::string> names;
    for (const auto &t : map.item_templates) {
        names[t.number] = t.name;
    }
    const RecipeTemplates temps{MAX_ITEM_TEMPLATES, [](int) { return true; },
                                [&](int n) { return names.count(n) ? names[n] : std::string("?"); }};
    int books = 0;

    for (const Recipes::Named &nb : map.recipes.books()) {
        RecipeBook again;
        TomlTable t;
        std::string text = book_toml(nb.name, *nb.book, temps);

        REQUIRE(toml_parse(text, t, err));
        REQUIRE(book_from_toml(t, again, temps, err));
        CHECK(again == *nb.book);
        books++;
    }
    CHECK(books == 4);

    TomlTable bad;
    RecipeBook b;

    REQUIRE(toml_parse("mixes = [[1, 2]]\n", bad, err));
    CHECK_FALSE(book_from_toml(bad, b, temps, err));
    CHECK(err == "mixes: every row has three values");
}

TEST_CASE("a fixture template becomes the tile's object and blocking flags, not an item")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int fixture = -1, usable = -1;

    for (int i = 0; i < (int)map.item_templates.size(); i++) {
        const ItemTemplate &t = map.item_templates[(size_t)i];
        const bool blocks = (table_int(t.table, "flags") & 3) != 0;

        if (Editor::is_fixture(t) && blocks && table_first(t.table, "sprite") > 0 && fixture < 0) {
            fixture = i;
        }
        if (!Editor::is_fixture(t) && usable < 0 && table_int(t.table, "driver") != 33) {
            usable = i;
        }
    }
    REQUIRE(fixture >= 0);
    REQUIRE(usable >= 0);
    int x = 900, y = 900;
    while (map.item_at(x, y) >= 0) {
        x++;
    }
    const size_t items = map.items.size();
    int item = 5;
    const ItemTemplate &t = map.item_templates[(size_t)fixture];
    const int64_t flags = table_int(t.table, "flags");

    REQUIRE(ed.place_template(fixture, x, y, item, err));
    CHECK(item == -1);
    CHECK(map.items.size() == items);
    CHECK(map.at(x, y).fsprite == table_first(t.table, "sprite"));
    CHECK(((map.at(x, y).flags & 1) != 0) == ((flags & 1) != 0));
    CHECK(((map.at(x, y).flags & 2) != 0) == ((flags & 2) != 0));
    ed.undo();
    CHECK(map.at(x, y).fsprite == 0);
    REQUIRE(ed.place_template(usable, x, y, item, err));
    CHECK(item >= 0);
    CHECK_FALSE(ed.place_template(fixture, x, y, item, err)); /* an item stands here */
}

TEST_CASE("a new pentagram gets the next number and the level, and temp 0")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int tmpl = -1;

    for (int i = 0; i < (int)map.item_templates.size(); i++) {
        if (table_int(map.item_templates[(size_t)i].table, "driver") == 33) {
            tmpl = i;
        }
    }
    REQUIRE(tmpl >= 0);
    int64_t most = 0;
    for (const PlacedItem &p : map.items) {
        const TomlValue *d = table_find(p.table, "data");
        if (table_int(p.table, "driver") == 33 && d && !d->array.empty()) {
            most = std::max(most, d->array[0].integer);
        }
    }
    ed.pentagram_level = 30;
    int x = 950, y = 950, item = -1;
    while (map.item_at(x, y) >= 0) {
        x++;
    }
    REQUIRE(ed.place_template(tmpl, x, y, item, err));
    const TomlValue *d = table_find(map.items[(size_t)item].table, "data");
    REQUIRE(d);
    CHECK(d->array[0].integer == most + 1);
    CHECK(d->array[9].integer == 30);
    CHECK(table_int(map.items[(size_t)item].table, "temp") == 0);
}

TEST_CASE("the floor brush puts down a variant of a ground that has them")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    std::set<int> seen;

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
    CHECK(ground_variant(959, 4, 5, [](int) { return 0; }) == 959 + 1 * 3 + 2);
    CHECK(ground_variant(1003, 0, 0, [](int) { return 1; }) == 1005);
    CHECK(ground_variant(1234, 0, 0, [](int) { return 1; }) == 1234);
}

TEST_CASE("the numbers and texts of a record are named")
{
    TomlTable item;
    std::string err;

    REQUIRE(toml_parse("driver = 33\n", item, err));
    const std::vector<std::string> attrib = field_labels(RecordKind::Character, "attrib", item, 5);
    const std::vector<std::string> skill = field_labels(RecordKind::Item, "skill", item, 50);
    const std::vector<std::string> data = field_labels(RecordKind::Item, "data", item, 10);

    CHECK(attrib[0] == "Braveness");
    CHECK(attrib[4] == "Strength");
    CHECK(skill[3] == "Sword");
    CHECK(data[0].find("penta_number") != std::string::npos);
    CHECK(data[9].find("level") != std::string::npos);
    CHECK(field_labels(RecordKind::Item, "name", item, 1)[0].empty());
    CHECK(field_columns(RecordKind::Item, "skill", 3) == std::vector<std::string>{"worn", "active", "needed"});
    CHECK(field_columns(RecordKind::Character, "hp", 5).size() == 5);
    CHECK(field_columns(RecordKind::Item, "sprite", 3).empty());
    CHECK(field_columns(RecordKind::Item, "hp", 2).empty());
    CHECK(field_columns(RecordKind::Item, "endurance", 3).size() == 3);
    CHECK(field_columns(RecordKind::Item, "light", 2) == std::vector<std::string>{"inactive", "active"});
    CHECK(slot_noun("npc_patrol_stops") == "patrol stop");
    CHECK(slot_noun("anything else") == "value");
    CHECK(driver_title(33).find("pentagram") != std::string::npos);
    CHECK(driver_title(250).empty());
}

TEST_CASE("the template lists are cut into groups")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    size_t fixtures = 0, objects = 0, monsters = 0, named = 0, plain = 0;

    for (const ItemTemplate &t : map.item_templates) {
        fixtures += in_item_group(t, ItemGroup::Fixtures, -1);
        objects += in_item_group(t, ItemGroup::Objects, -1);
    }
    CHECK(fixtures > 0);
    CHECK(objects > 0);
    CHECK(fixtures + objects == map.item_templates.size());
    for (const Npc &n : map.npcs) {
        monsters += in_char_group(n, CharGroup::Monsters);
        named += in_char_group(n, CharGroup::Named);
        plain += in_char_group(n, CharGroup::All);
        const bool both = in_char_group(n, CharGroup::Monsters) && in_char_group(n, CharGroup::Named);
        CHECK_FALSE(both);
    }
    CHECK(plain == map.npcs.size());
    CHECK(monsters > 0);
    CHECK(named > 0);
    CHECK(named < plain);
    const std::vector<int> drivers = drivers_in_use(map.item_templates);
    CHECK(std::find(drivers.begin(), drivers.end(), 33) != drivers.end());
    size_t pentagrams = 0;
    for (const ItemTemplate &t : map.item_templates) {
        pentagrams += in_item_group(t, ItemGroup::All, 33);
    }
    CHECK(pentagrams >= 1);
}

TEST_CASE("a selection takes the layers the mask lets through, and the flag filter keeps flagged tiles")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int x0 = 491, y0 = 504, x1 = 520, y1 = 520; /* the Temple of Skua */
    SelectMask all;
    const Selection everything = ed.select_rect(x0, y0, x1, y1, all);

    CHECK(everything.tiles.size() == 30u * 17u);
    CHECK_FALSE(everything.npcs.empty());
    SelectMask only_items = all;

    only_items.tiles = only_items.npcs = false;
    const Selection items = ed.select_rect(x0, y0, x1, y1, only_items);
    CHECK(items.tiles.empty());
    CHECK(items.npcs.empty());
    CHECK(items.items == everything.items);

    SelectMask indoors = all;
    indoors.flags = 1u << 2; /* MF_INDOORS */
    const Selection in = ed.select_rect(x0, y0, x1, y1, indoors);
    CHECK_FALSE(in.tiles.empty());
    for (int i : in.tiles) {
        CHECK((map.tiles[(size_t)i].flags & indoors.flags) != 0);
    }

    /* clearing a flag on the selected tiles is one undo step */
    SelectMask tiles_only = indoors;
    tiles_only.items = tiles_only.npcs = false;
    const Selection flagged = ed.select_rect(x0, y0, x1, y1, tiles_only);
    const int n = ed.edit_flags(flagged, indoors.flags, FlagAction::Clear);
    CHECK(n == (int)flagged.tiles.size());
    CHECK(ed.select_rect(x0, y0, x1, y1, tiles_only).tiles.empty());
    ed.undo();
    CHECK(ed.select_rect(x0, y0, x1, y1, tiles_only).tiles.size() == flagged.tiles.size());
    ed.edit_flags(flagged, 1u << 0, FlagAction::Toggle);
    ed.edit_flags(flagged, 1u << 0, FlagAction::Toggle);
    ed.set_layer(flagged, Layer::Zone, 2);
    for (int i : flagged.tiles) {
        CHECK(map.tiles[(size_t)i].zone == 2);
    }

    /* the wand: the connected tiles that carry the flag */
    const int fx = *flagged.tiles.begin() % MAP_SIZE, fy = *flagged.tiles.begin() / MAP_SIZE;
    const Selection wand = ed.select_connected(fx, fy, tiles_only);
    CHECK_FALSE(wand.tiles.empty());
    CHECK(wand.tiles.count(fy * MAP_SIZE + fx) == 1u);
    CHECK(ed.select_connected(0, 0, tiles_only).tiles.empty()); /* no such flag there */

    Selection s = ed.select_at(fx, fy, all);
    Editor::combine(s, ed.select_at(fx + 1, fy, all), SelectMode::Add);
    CHECK(s.tiles.size() == 2u);
    Editor::combine(s, ed.select_at(fx, fy, all), SelectMode::Remove);
    CHECK(s.tiles.size() == 1u);
    /* Ctrl never adds: taking out a tile that is not selected changes nothing */
    Editor::combine(s, ed.select_at(fx, fy, all), SelectMode::Remove);
    CHECK(s.tiles.size() == 1u);
    CHECK(s.tiles.count(fy * MAP_SIZE + fx) == 0u);

    /* a masked cut leaves the layers it does not take */
    const size_t before_items = map.items.size();
    SelectMask just_tiles = all;
    just_tiles.items = just_tiles.npcs = false;
    ed.cut(x0, y0, x1, y1, just_tiles);
    CHECK(map.at(x0 + 1, y0 + 1).flags == 0);
    int alive = 0;
    for (const PlacedItem &p : map.items) {
        alive += !p.deleted;
    }
    CHECK(alive > 0);
    CHECK(map.items.size() == before_items);
}

TEST_CASE("areas are edited, added and deleted with undo, and saved as areas.toml")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    CHECK(map.areas_from_file);
    CHECK(map.areas == default_areas());
    Editor ed(map);
    Area skua = map.areas[4];

    REQUIRE(skua.name == "Temple of Skua");
    skua.name = "Skua's Temple";
    skua.x2 += 3;
    REQUIRE(ed.edit_area(4, skua, err));
    CHECK(ed.dirty());
    CHECK(map.areas[4].name == "Skua's Temple");
    ed.undo();
    CHECK(map.areas[4].name == "Temple of Skua");
    ed.redo();
    CHECK(map.areas[4].x2 == skua.x2);

    Area bad = skua;
    bad.x1 = bad.x2 + 1;
    CHECK_FALSE(ed.edit_area(4, bad, err));
    bad = skua;
    bad.name.clear();
    CHECK_FALSE(ed.edit_area(4, bad, err));
    bad = skua;
    bad.y2 = 5000;
    CHECK_FALSE(ed.edit_area(4, bad, err));

    const size_t count = map.areas.size();
    const int made = ed.add_area({10, 10, 20, 20, "New Place", 2}, err);
    REQUIRE(made == (int)count);
    CHECK(ed.delete_area(made));
    CHECK(map.areas.size() == count);
    ed.undo();
    CHECK(map.areas.size() == count + 1);

    /* save into a scratch folder: the file reads back as the same areas */
    Scratch s("studio-test-areas");
    int written = 0;

    fs::create_directories(s.dir);
    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(fs::exists(s.dir / "areas.toml"));
    std::ifstream in(s.dir / "areas.toml");
    std::stringstream ss;
    TomlTable t;
    std::vector<Area> back;

    ss << in.rdbuf();
    REQUIRE(toml_parse(ss.str(), t, err));
    REQUIRE(areas_from_toml(t, MAP_SIZE, back, err));
    CHECK(back == map.areas);
    CHECK_FALSE(ed.dirty());
}

TEST_CASE(
        "recipes are edited with undo, refused when the server would refuse them, and only the changed books are saved")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    REQUIRE_FALSE(ed.dirty());
    const Recipes before = map.recipes;
    REQUIRE(before.ring.rows.size() > 0);

    /* one more row in the polish book */
    Recipes more = map.recipes;
    const int base = before.potion.rows[0].base, result = before.potion.rows[0].result;

    more.polish.rows.push_back({base, 0, result, ""});
    CHECK(ed.edit_recipes(more, err));
    CHECK(map.recipes.polish.rows.size() == before.polish.rows.size() + 1);
    CHECK(ed.recipes_changed());
    CHECK(ed.dirty());

    /* a template that does not exist, or a row with neither result nor refusal, is refused and changes nothing */
    Recipes bad = map.recipes;

    bad.polish.rows.push_back({MAX_ITEM_TEMPLATES - 1, 0, result, ""});
    bool missing = true;

    for (const ItemTemplate &t : map.item_templates) {
        missing = missing && t.number != MAX_ITEM_TEMPLATES - 1;
    }
    if (missing) {
        CHECK_FALSE(ed.edit_recipes(bad, err));
        CHECK(map.recipes.polish.rows.size() == before.polish.rows.size() + 1);
    }
    Recipes empty_row = map.recipes;

    empty_row.polish.rows.push_back({base, 0, 0, ""});
    CHECK_FALSE(ed.edit_recipes(empty_row, err));

    /* the soulstone's equipment too */
    Recipes stone = map.recipes;

    stone.soulstone_equipment.erase(stone.soulstone_equipment.begin());
    CHECK(ed.edit_recipes(stone, err));

    /* save: the polish book and the soulstone are written, the others are not */
    Scratch s("studio-test-recipes");
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(written == 2);
    CHECK(fs::exists(s.dir / "recipes" / "polish.toml"));
    CHECK(fs::exists(s.dir / "recipes" / "soulstone.toml"));
    CHECK_FALSE(fs::exists(s.dir / "recipes" / "potion.toml"));
    CHECK_FALSE(ed.dirty());
    ed.undo();
    CHECK(ed.recipes_changed()); /* undone: differs from what was saved */
    ed.undo();
    CHECK(map.recipes.polish.rows.size() == before.polish.rows.size());
    CHECK(map.recipes.soulstone_equipment == before.soulstone_equipment);
    CHECK(ed.recipes_changed()); /* the saved files hold the edits, so the undone state counts as changed */
    ed.redo();
    ed.redo();
    CHECK_FALSE(ed.recipes_changed());
}

namespace {
/* a w x h PNG of one colour with a half-clear corner pixel */
void write_test_png(const fs::path &file, int w, int h, Uint8 r)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(s);
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, r, 40, 90, 255));
    REQUIRE(SDL_SavePNG(s, file.string().c_str()));
    SDL_DestroySurface(s);
}
} // namespace

namespace {

SDL_Surface *blank(int w, int h)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);

    REQUIRE(s);
    SDL_FillSurfaceRect(s, nullptr, 0);
    return s;
}

void paint(SDL_Surface *s, int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b)
{
    const SDL_Rect box = {x, y, w, h};

    SDL_FillSurfaceRect(s, &box, SDL_MapSurfaceRGBA(s, r, g, b, 255));
}

int alpha_at(SDL_Surface *s, int x, int y)
{
    Uint8 r, g, b, a = 0;

    SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a);
    return a;
}

} // namespace

TEST_CASE("fitting art: whole blocks, a keyed background, one offset for every frame")
{
    std::string err;
    SDL_Surface *one = blank(100, 80), *two = blank(100, 80);

    for (SDL_Surface *s : {one, two}) {
        paint(s, 0, 0, 100, 80, 255, 0, 255); /* a flat background */
    }
    paint(one, 40, 20, 10, 40, 200, 10, 10);
    paint(two, 45, 20, 10, 40, 10, 200, 10); /* the second frame has moved 5 to the right */
    FitOptions opt;

    opt.key = true;
    opt.trim = true;
    std::vector<SDL_Surface *> out = fit_frames({one, two}, opt, 512, err);

    REQUIRE(out.size() == 2);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 64);
    CHECK(out[1]->w == out[0]->w);
    /* together they are 15 wide and stand on the bottom middle; the step between them stays */
    CHECK(alpha_at(out[0], 8, 63) == 255);
    CHECK(alpha_at(out[0], 7, 63) == 0);
    CHECK(alpha_at(out[1], 13, 63) == 255);
    CHECK(alpha_at(out[1], 12, 63) == 0);
    free_frames(out);

    opt.height = 20; /* half as high */
    out = fit_frames({one, two}, opt, 512, err);
    REQUIRE(out.size() == 2);
    CHECK(out[0]->h == 32);
    CHECK(alpha_at(out[0], 16, 31 - 19) + alpha_at(out[0], 13, 31 - 19) > 0);
    CHECK(alpha_at(out[0], 16, 31 - 21) == 0);
    free_frames(out);

    opt = FitOptions();
    opt.key = true;
    out = fit_frames({one}, opt, 512, err); /* not trimmed: it keeps its place from the bottom middle */
    REQUIRE(out.size() == 1);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 64);
    CHECK(alpha_at(out[0], 16 - 10, 64 - 80 + 20) == 255);
    free_frames(out);
    opt.tolerance = 255;
    CHECK(fit_frames({one}, opt, 512, err).empty()); /* everything is background */
    CHECK_FALSE(err.empty());
    SDL_DestroySurface(one);
    SDL_DestroySurface(two);
}

TEST_CASE("a floor tile keeps the game's diamond; a lowered wall keeps its foot")
{
    std::string err;
    SDL_Surface *square = blank(32, 32);

    paint(square, 0, 0, 32, 32, 90, 90, 90);
    SDL_Surface *floor = floor_tile(square, err);

    REQUIRE(floor);
    int lit = 0;

    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 32; x++) {
            lit += alpha_at(floor, x, y) != 0;
        }
    }
    CHECK(lit == 256); /* 4, 8 .. 32 .. 4 over rows 17 to 31 */
    CHECK(alpha_at(floor, 14, 17));
    CHECK_FALSE(alpha_at(floor, 13, 17));
    CHECK(alpha_at(floor, 0, 24));
    CHECK_FALSE(alpha_at(floor, 16, 16));
    SDL_Surface *wrong = blank(64, 64);

    CHECK_FALSE(floor_tile(wrong, err));
    SDL_Surface *wall = blank(64, 96);

    paint(wall, 0, 0, 64, 96, 1, 2, 3);
    SDL_Surface *low = lowered(wall, 20);

    REQUIRE(low);
    CHECK(low->w == 64);
    CHECK(low->h == 32);
    CHECK(alpha_at(low, 0, 31));
    CHECK(alpha_at(low, 0, 12));
    CHECK_FALSE(alpha_at(low, 0, 11));
    for (SDL_Surface *s : {square, floor, wrong, wall, low}) {
        SDL_DestroySurface(s);
    }
}

TEST_CASE("a character's frames: 392 pictures at the offsets the client draws")
{
    const std::vector<int> &offsets = character_offsets();

    REQUIRE(offsets.size() == 392);
    CHECK(offsets.back() == 447);
    CHECK(std::adjacent_find(offsets.begin(), offsets.end()) == offsets.end());
    /* the ratling warrior's pictures in the game are exactly these */
    SpriteFiles files;
    std::string err;

    REQUIRE(files.scan(REPO + "/../Resources/Graphics", err));
    std::vector<int> have;

    for (int k = 0; k < CHARACTER_BLOCK; k++) {
        if (files.has_file(14288 + k)) {
            have.push_back(k);
        }
    }
    CHECK(have == offsets);
}

TEST_CASE("the art library is written and read back; its numbers are not given out")
{
    Scratch s("studio-test-art");
    ArtLibrary art;
    std::string err;

    CHECK(art.load(s.dir.string(), err));
    CHECK(art.entries.empty());
    art.entries.push_back({"A \"quoted\" lamp", ArtKind::Object, FIRST_NEW_SPRITE, 8, 2});
    art.entries.push_back({"Golem", ArtKind::Character, 64512, CHARACTER_BLOCK, 0});
    REQUIRE(art.save(s.dir.string(), err));
    ArtLibrary again;

    REQUIRE(again.load(s.dir.string(), err));
    REQUIRE(again.entries.size() == 2);
    CHECK(again.entries[0].name == "A \"quoted\" lamp");
    CHECK(again.entries[1].kind == ArtKind::Character);
    CHECK(again.at(FIRST_NEW_SPRITE + 7) == &again.entries[0]);
    CHECK_FALSE(again.at(FIRST_NEW_SPRITE + 8));
    s.write("art.toml", "art = [ [\"x\", \"nothing\", 1, 1, 0] ]\n");
    CHECK_FALSE(again.load(s.dir.string(), err));
    write_test_png(s.dir / "00001.png", 32, 32, 10);
    SpriteFiles files;

    REQUIRE(files.scan(s.dir.string(), err));
    files.hold(FIRST_NEW_SPRITE, 8);
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 8);
}

TEST_CASE("art is added as a run of numbers and can be taken out again")
{
    namespace fs = std::filesystem;
    Scratch s("studio-test-art-add");
    SpriteFiles files;
    ArtLibrary library;
    std::string err;

    write_test_png(s.dir / "00001.png", 32, 32, 10);
    write_test_png(s.dir / "sheet.png", 64, 32, 90); /* two 32 x 32 cells */
    REQUIRE(files.scan(s.dir.string(), err));
    files.hold(FIRST_NEW_SPRITE + 1, 1); /* a gap of one number is too small for two pictures */
    std::vector<SDL_Surface *> pics = read_sheet((s.dir / "sheet.png").string(), 2, 1, err);

    REQUIRE(pics.size() == 2);
    Art art;

    art.name = "Lamp";
    art.status = ART_PAIR;
    REQUIRE(add_art(files, library, s.dir.string(), art, pics, err) == FIRST_NEW_SPRITE + 2);
    free_frames(pics);
    CHECK(files.has_file(FIRST_NEW_SPRITE + 3));
    REQUIRE(library.entries.size() == 1);
    CHECK(library.entries[0].count == 2);
    CHECK(files.next_run(2) == FIRST_NEW_SPRITE + 4);
    CHECK(folder_pictures(s.dir.string()).size() == 4);
    ArtLibrary again;

    REQUIRE(again.load(s.dir.string(), err));
    CHECK(again.entries.size() == 1);
    REQUIRE(remove_art(files, library, s.dir.string(), 0, err));
    CHECK(library.entries.empty());
    CHECK_FALSE(files.has_file(FIRST_NEW_SPRITE + 2));
    CHECK(files.next_run(2) == FIRST_NEW_SPRITE + 2);
    CHECK(fs::exists(s.dir / ".removed" / (std::to_string(FIRST_NEW_SPRITE + 2) + ".png")));
    CHECK(add_art(files, library, s.dir.string(), art, {}, err) == -1);
}

TEST_CASE("a character: exported, added back into a block of its own, the same pictures")
{
    namespace fs = std::filesystem;
    Scratch s("studio-test-art-character");
    SpriteFiles real, files;
    ArtLibrary library;
    std::string err;

    REQUIRE(real.scan(REPO + "/../Resources/Graphics", err));
    REQUIRE(export_character(real, 14288, (s.dir / "set").string(), err) == 392);
    CHECK(export_character(real, 14288, (s.dir / "set").string(), err) == -1); /* nothing is replaced */

    write_test_png(s.dir / "00001.png", 32, 32, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    CHECK(files.next_block(CHARACTER_BLOCK) == 64464); /* a set of the game's: 2000 + n * 1024 */
    const std::map<int, std::string> at = offset_files(folder_pictures((s.dir / "set").string()), err);

    REQUIRE(at.size() == 392);
    std::map<int, SDL_Surface *> pics;

    for (const auto &[offset, file] : at) {
        const std::vector<SDL_Surface *> one = read_pictures({file}, err);

        REQUIRE(one.size() == 1);
        pics[offset] = one[0];
    }
    std::map<int, SDL_Surface *> none;

    CHECK(add_character(files, library, s.dir.string(), "Rat", none, err) == -1);
    SDL_DestroySurface(pics[447]); /* a set with one picture left out is taken as it is */
    pics.erase(447);
    REQUIRE(add_character(files, library, s.dir.string(), "Rat", pics, err) == 64464);
    CHECK_FALSE(files.has_file(64464 + 447));
    CHECK(files.count() == 392);
    CHECK(library.entries[0].count == CHARACTER_BLOCK);
    CHECK(files.next_block(CHARACTER_BLOCK) == 63440);
    for (const int offset : {0, 66, 446}) {
        const std::vector<SDL_Surface *> back = read_pictures({files.path(64464 + offset)}, err);

        REQUIRE(back.size() == 1);
        REQUIRE(back[0]->w == pics[offset]->w);
        REQUIRE(back[0]->h == pics[offset]->h);
        bool same = true;

        for (int y = 0; y < back[0]->h; y++) {
            same = same && !SDL_memcmp((const Uint8 *)back[0]->pixels + (size_t)y * (size_t)back[0]->pitch,
                                       (const Uint8 *)pics[offset]->pixels + (size_t)y * (size_t)pics[offset]->pitch,
                                       (size_t)back[0]->w * 4);
        }
        CHECK(same);
        SDL_DestroySurface(back[0]);
    }
    for (auto &[offset, surface] : pics) {
        SDL_DestroySurface(surface);
    }
    MapData map;
    SpriteKinds kinds;

    REQUIRE(map.load(CONTENT, err));
    kinds.build(map, &library);
    CHECK(kinds.of(64464) == SpriteKind::Character);
    REQUIRE(remove_art(files, library, s.dir.string(), 0, err));
    CHECK(files.count() == 1);
    CHECK(files.next_block(CHARACTER_BLOCK) == 64464);
}

TEST_CASE("ground tiles from pictures of any width, keyed and cut to the diamond")
{
    std::string err;
    SDL_Surface *big = blank(64, 64), *odd = blank(32, 40);
    FitOptions opt;

    paint(big, 0, 0, 64, 64, 255, 0, 255);
    paint(big, 0, 32, 64, 32, 40, 120, 40);
    opt.key = true;
    std::vector<SDL_Surface *> out = floor_tiles({big, big}, opt, err);

    REQUIRE(out.size() == 2);
    CHECK(out[0]->w == 32);
    CHECK(out[0]->h == 32);
    CHECK(alpha_at(out[0], 16, 24));
    CHECK_FALSE(alpha_at(out[0], 0, 17));
    free_frames(out);
    CHECK(floor_tiles({big, odd}, opt, err).empty()); /* all or none */
    CHECK_FALSE(err.empty());
    SDL_DestroySurface(big);
    SDL_DestroySurface(odd);
}

TEST_CASE("the Terrain Builder's grid leads with the added ground or walls")
{
    ArtLibrary art;

    art.entries.push_back({"Moss", ArtKind::Floor, 40000, 2, 0});
    art.entries.push_back({"Brick", ArtKind::Wall, 40010, 4, 0});
    art.entries.push_back({"Lamp", ArtKind::Object, 40020, 1, 0});
    const std::vector<int> spare = {40000, 40001, 40010, 40011, 40012, 40013, 40020};

    CHECK(terrain_sprites(art, false, {1008, 40001}, spare) == std::vector<int>{40000, 40001, 1008, 40020});
    CHECK(terrain_sprites(art, true, {500}, spare) == std::vector<int>{40010, 40012, 500, 40020});
}

TEST_CASE("a character's files are matched by the last number in their names")
{
    std::string err;
    std::map<int, std::string> at = offset_files({"a/walk_000.png", "a/v2_066.png", "a/notes.png", "a/x500.png"}, err);

    CHECK(at.size() == 2); /* 500 is no picture of a character, notes has no number */
    CHECK(at[66] == "a/v2_066.png");
    at = offset_files({"14288.png", "14354.png"}, err); /* sprite numbers: counted from the smallest */
    CHECK(at[0] == "14288.png");
    CHECK(at[66] == "14354.png");
    at = offset_files({"14296.png", "14354.png"}, err); /* the set's first picture left out: nothing shifts */
    CHECK(at[8] == "14296.png");
    CHECK(at[66] == "14354.png");
    CHECK(offset_files({"8.png", "008.png"}, err).empty());
    CHECK(err.find("two files") != std::string::npos);
    CHECK(offset_name(66) == "walk down-left, frame 3 (66)");
}

TEST_CASE("fitting moves a picture by its own nudge")
{
    std::string err;
    SDL_Surface *one = blank(32, 32);

    paint(one, 16, 20, 1, 1, 9, 9, 9);
    const std::vector<SDL_Point> nudge = {{0, 0}, {3, -2}};
    std::vector<SDL_Surface *> out = fit_frames({one, one}, FitOptions(), 512, err, &nudge);

    REQUIRE(out.size() == 2);
    CHECK(alpha_at(out[0], 16, 20));
    CHECK(alpha_at(out[1], 19, 18));
    CHECK_FALSE(alpha_at(out[1], 16, 20));
    free_frames(out);
    SDL_DestroySurface(one);
}

TEST_CASE("added art on an item: the picture, the second one and the animation status")
{
    const auto numbers = [](const TomlTable &t, const char *key) {
        std::vector<int64_t> out;

        for (const TomlValue &v : toml_find(t, key)->array) {
            out.push_back(v.integer);
        }
        return out;
    };
    TomlTable fields;
    Art art;

    art.first = 40000;
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 8;
    apply_art(fields, art); /* the draft's second picture stays empty */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 0});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{8, 8});
    art.status = ART_PAIR;
    apply_art(fields, art);
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40001});
    CHECK(numbers(fields, "status") == std::vector<int64_t>{0, 0});
    art.status = 0;
    apply_art(fields, art); /* a second picture the draft had follows the first */
    CHECK(numbers(fields, "sprite") == std::vector<int64_t>{40000, 40000});
}

TEST_CASE("what uses added art")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Art art;

    art.first = FIRST_NEW_SPRITE + 1000; /* past any art added with Studio */
    art.count = 1;
    CHECK(art_uses(map, art).empty());
    art.first = map.at(0, 0).sprite;
    CHECK_FALSE(art_uses(map, art).empty());
}

TEST_CASE("a PNG is imported as the next free sprite, refused when the number or the picture is wrong")
{
    Scratch s("studio-test-import");
    SpriteFiles files;
    std::string err;

    write_test_png(s.dir / "00001.png", 4, 4, 10);
    write_test_png(s.dir / (std::to_string(FIRST_NEW_SPRITE) + ".png"), 4, 4, 20); /* the first new number is taken */
    REQUIRE(files.scan(s.dir.string(), err));
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 1);
    CHECK(files.next_free(1, 5) == 2);

    write_test_png(s.dir / "picture.png", 20, 30, 200);
    CHECK(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE + 1, true, err));
    CHECK(files.has_file(FIRST_NEW_SPRITE + 1));
    CHECK(files.count() == 3);
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 2);
    const SpriteInfo info = read_sprite_info(files.path(FIRST_NEW_SPRITE + 1));

    CHECK(info.ok);
    CHECK(info.w == 32); /* padded to whole 32 pixel blocks */
    CHECK(info.h == 32);
    CHECK(info.r == 200);
    /* the folder only holds the picture; scanning again finds it */
    SpriteFiles again;

    REQUIRE(again.scan(s.dir.string(), err));
    CHECK(again.has_file(FIRST_NEW_SPRITE + 1));
    CHECK(again.count() == 3);

    /* refusals leave everything as it was */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE + 1, true, err)); /* taken */
    CHECK(err.find("already") != std::string::npos);
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), ITEM_SPRITE_MAX + 1, true,
                                 err)); /* above an item's limit */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), CLIENT_SPRITE_MAX + 1, false,
                                 err)); /* above the client's table */
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), 0, true, err));
    CHECK_FALSE(files.import_png((s.dir / "missing.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    s.write("notpng.png", "this is not a picture");
    CHECK_FALSE(files.import_png((s.dir / "notpng.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    write_test_png(s.dir / "huge.png", 600, 20, 1);
    CHECK_FALSE(files.import_png((s.dir / "huge.png").string(), FIRST_NEW_SPRITE + 2, true, err));
    CHECK(err.find("at most") != std::string::npos);
    CHECK_FALSE(files.has_file(FIRST_NEW_SPRITE + 2));
    CHECK(files.next_free() == FIRST_NEW_SPRITE + 2);
}

TEST_CASE("a sheet is cut into equal cells, one sprite each, refused when it does not divide")
{
    Scratch s("studio-test-sheet");
    SpriteFiles files;
    std::string err;
    std::vector<int> made;

    write_test_png(s.dir / "00001.png", 4, 4, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    write_test_png(s.dir / "sheet.png", 12, 4, 90); /* three 4 x 4 cells */
    CHECK_FALSE(files.import_sheet((s.dir / "sheet.png").string(), 5, 1, FIRST_NEW_SPRITE, made, err));
    CHECK(err.find("divide") != std::string::npos);
    CHECK(files.count() == 1);
    REQUIRE(files.import_sheet((s.dir / "sheet.png").string(), 3, 1, FIRST_NEW_SPRITE, made, err));
    REQUIRE(made.size() == 3);
    CHECK(made[0] == FIRST_NEW_SPRITE);
    CHECK(made[2] == FIRST_NEW_SPRITE + 2);
    for (int nr : made) {
        const SpriteInfo info = read_sprite_info(files.path(nr));

        CHECK(info.ok);
        CHECK(info.w == 32); /* each cell is padded to a whole block */
        CHECK(info.h == 32);
        CHECK(info.r == 90);
    }
    REQUIRE(files.import_sheet((s.dir / "sheet.png").string(), 1, 1, FIRST_NEW_SPRITE, made,
                               err)); /* goes round the taken ones */
    CHECK(made[0] == FIRST_NEW_SPRITE + 3);
    CHECK(files.count() == 5);
}

TEST_CASE("map check: missing pictures, unknown zones, NPCs in walls and doubled names are found")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    SpriteFiles files;
    Scratch s("studio-test-check");

    write_test_png(s.dir / "00001.png", 4, 4, 10);
    REQUIRE(files.scan(s.dir.string(), err));
    map.tiles[(size_t)(10 + 10 * MAP_SIZE)].sprite = 12345; /* no such picture */
    map.tiles[(size_t)(11 + 10 * MAP_SIZE)].zone = 4242;    /* no such zone */
    map.areas.push_back(map.areas.front());                 /* the same name twice */
    const std::vector<MapIssue> found = check_map(map, &files, 100000);
    bool floor = false, zone = false, twice = false;

    for (const MapIssue &i : found) {
        floor |= i.text.find("background sprite 12345") != std::string::npos && i.x == 10 && i.y == 10;
        zone |= i.text.find("zone 4242") != std::string::npos && i.x == 11;
        twice |= i.text.find("two areas are called") != std::string::npos;
    }
    CHECK(floor);
    CHECK(zone);
    CHECK(twice);
    CHECK(check_map(map, &files, 3).size() == 3); /* the limit */
    bool skipped = true;

    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        skipped &=
                i.text.find("picture") == std::string::npos; /* without a file list the picture checks are left out */
    }
    CHECK(skipped);
}

TEST_CASE("workspaces: each has tools, its own brush layer and overlays; switching keeps a tool it has")
{
    for (int i = 0; i < WORKSPACES; i++) {
        const Workspace w = (Workspace)i;
        const WorkspaceInfo &info = workspace_info(w);

        CHECK(info.id == w);
        CHECK((info.tool_count > 0) == info.uses_map); /* a workspace without a map has no tools */
        const bool first_ok = info.tool_count == 0 || workspace_has_tool(w, info.tools[0]);

        CHECK(first_ok);
        CHECK(workspace_tool(w, info.tools[0]) == info.tools[0]);
    }
    /* a tool the workspace lacks falls back to its first */
    CHECK(workspace_tool(Workspace::Areas, Tool::Pencil) == Tool::Select);
    CHECK(workspace_tool(Workspace::Flags, Tool::Pencil) == Tool::Pencil);
    CHECK_FALSE(workspace_has_tool(Workspace::Terrain, Tool::Wand));
    CHECK(workspace_has_tool(Workspace::Flags, Tool::Wand));
    CHECK_FALSE(workspace_has_tool(Workspace::Npcs, Tool::Pencil));
    /* the Move workflow only selects; the Terrain Builder only paints floors and fsprites and selects */
    for (const Tool t : {Tool::Pencil, Tool::Rect, Tool::Fill, Tool::Pick, Tool::Item, Tool::Wand, Tool::Area}) {
        CHECK_FALSE(workspace_has_tool(Workspace::Move, t));
    }
    CHECK(workspace_info(Workspace::Move).tool_count == 2);
    CHECK(workspace_has_tool(Workspace::Move, Tool::Select));
    CHECK(workspace_has_tool(Workspace::Move, Tool::Region));
    for (const Tool t : {Tool::Item, Tool::Wand, Tool::Area}) {
        CHECK_FALSE(workspace_has_tool(Workspace::Terrain, t));
    }
    CHECK(workspace_has_tool(Workspace::Terrain, Tool::Pencil));
    CHECK(workspace_info(Workspace::Move).mask.items);
    CHECK(workspace_info(Workspace::Move).mask.npcs);
    CHECK_FALSE(workspace_info(Workspace::Terrain).mask.items);
    CHECK(workspace_works_on_tiles(Workspace::Move));
    /* the layer belongs to the workspace, but Terrain keeps a floor or object choice */
    CHECK(workspace_layer(Workspace::Flags, Layer::Floor) == Layer::Flags);
    CHECK(workspace_layer(Workspace::Zones, Layer::Flags) == Layer::Zone);
    CHECK(workspace_layer(Workspace::Terrain, Layer::Fsprite) == Layer::Fsprite);
    CHECK(workspace_layer(Workspace::Terrain, Layer::Flags) == Layer::Floor);
    /* each shows what its work needs */
    CHECK(workspace_has_tool(Workspace::Areas, Tool::Area));
    /* the view toggles are one set for all; only the overlays are tied to their own workspace */
    CHECK(workspace_info(Workspace::Npcs).view.show_npcs);
    CHECK(workspace_info(Workspace::Terrain).view.show_npcs);
    CHECK_FALSE(workspace_info(Workspace::Areas).view.area_names);
    CHECK_FALSE(workspace_info(Workspace::Zones).view.zone_overlay);
    CHECK(hidden_wall_sprite(1210) == 1211);
    CHECK(workspace_info(Workspace::Items).mask.items);
    CHECK_FALSE(workspace_info(Workspace::Items).mask.tiles);
    CHECK(workspace_works_on_tiles(Workspace::Flags));
    CHECK_FALSE(workspace_works_on_tiles(Workspace::Items));
    /* --workspace takes a name or a prefix, any case */
    Workspace w = Workspace::Terrain;

    CHECK(workspace_named("AREAS", w));
    CHECK(w == Workspace::Areas);
    CHECK(workspace_named("npc", w));
    CHECK(w == Workspace::Npcs);
    CHECK(workspace_named("rec", w));
    CHECK(w == Workspace::Recipes);
    CHECK_FALSE(workspace_info(Workspace::Recipes).uses_map);
    CHECK_FALSE(workspace_named("nothing", w));
    CHECK_FALSE(workspace_named("", w));
}

TEST_CASE("a save backs up what it changes and the last save can be undone")
{
    Scratch s("studio_backup_test");
    std::string err, what;

    s.write("a.toml", "old a");
    s.write("b.toml", "old b");
    REQUIRE(apply_file_ops(s.dir,
                           {{s.dir / "a.toml", false, "new a"},
                            {s.dir / "b.toml", true, ""},
                            {s.dir / "sub" / "c.toml", false, "new c"}},
                           err));
    CHECK(slurp(s.dir / "a.toml") == "new a");
    CHECK_FALSE(fs::exists(s.dir / "b.toml"));
    CHECK(slurp(s.dir / "sub" / "c.toml") == "new c");
    CHECK_FALSE(fs::exists(s.dir / "a.toml.tmp"));
    CHECK(backup_count(s.dir) == 1);

    REQUIRE(restore_last_backup(s.dir, what, err));
    CHECK(slurp(s.dir / "a.toml") == "old a");
    CHECK(slurp(s.dir / "b.toml") == "old b");
    CHECK_FALSE(fs::exists(s.dir / "sub" / "c.toml")); /* made by that save */
    CHECK(backup_count(s.dir) == 0);
    CHECK_FALSE(restore_last_backup(s.dir, what, err));
}

TEST_CASE("a save that cannot finish changes nothing")
{
    Scratch s("studio_atomic_test");
    std::string err;

    s.write("a.toml", "old a");
    fs::create_directories(s.dir / "blocked.toml"); /* a folder where the file should go: the rename fails */
    s.write("z.toml", "old z");
    const std::vector<FileOp> ops = {{s.dir / "a.toml", false, "new a"},
                                     {s.dir / "blocked.toml", false, "new blocked"},
                                     {s.dir / "z.toml", false, "new z"}};

    CHECK_FALSE(apply_file_ops(s.dir, ops, err));
    CHECK(slurp(s.dir / "a.toml") == "old a");
    CHECK(slurp(s.dir / "z.toml") == "old z");
    CHECK_FALSE(fs::exists(s.dir / "a.toml.tmp"));
    CHECK_FALSE(fs::exists(s.dir / "z.toml.tmp"));
    CHECK(backup_count(s.dir) == 0);
    CHECK_FALSE(apply_file_ops(s.dir, {{s.dir.parent_path() / "outside.toml", false, "x"}}, err));
}

TEST_CASE("only the newest backups are kept")
{
    Scratch s("studio_prune_test");
    std::string err;

    for (int i = 0; i < BACKUPS_KEPT + 5; i++) {
        REQUIRE(apply_file_ops(s.dir, {{s.dir / "a.toml", false, std::to_string(i)}}, err));
    }
    CHECK(backup_count(s.dir) == BACKUPS_KEPT);
}

TEST_CASE("the content folder is checked before Studio opens it")
{
    Scratch s("studio_folder_test");

    CHECK_FALSE(check_content_folder((s.dir / "nothing").string()).errors.empty());
    CHECK_FALSE(check_content_folder(s.dir.string()).errors.empty()); /* map/ holds no chunk */
    s.write("map/00-00.toml", "x");
    const ContentCheck ok = check_content_folder(s.dir.string());

    CHECK(ok.errors.empty());
    CHECK_FALSE(ok.warnings.empty()); /* no items/ yet */
    CHECK_FALSE(fs::exists(s.dir / ".studio-write-test"));
    CHECK(server_warning({}).empty());
    CHECK(server_warning({42}).find("42") != std::string::npos);
}

TEST_CASE("a sprite import leaves no temporary file and never replaces a picture")
{
    Scratch s("studio_import_tmp_test");
    std::string err;

    fs::create_directories(s.dir / "gfx");
    write_test_png(s.dir / "gfx" / "00001.png", 4, 4, 10);
    write_test_png(s.dir / "picture.png", 8, 8, 200);
    SpriteFiles files;

    REQUIRE(files.scan((s.dir / "gfx").string(), err));
    REQUIRE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE, true, err));
    int tmp = 0;

    for (const auto &e : fs::directory_iterator(s.dir / "gfx")) {
        tmp += e.path().extension() == ".tmp";
    }
    CHECK(tmp == 0);
    CHECK(fs::exists(s.dir / "gfx" / (std::to_string(FIRST_NEW_SPRITE) + ".png")));
    CHECK_FALSE(files.import_png((s.dir / "picture.png").string(), FIRST_NEW_SPRITE, true, err));
}

TEST_CASE("the original packaged graphics are read and match the converted sprites")
{
    const fs::path pack = fs::path(STUDIO_SOURCE_DIR) / "../../Resources/Packaged Graphics";
    const fs::path converted = fs::path(STUDIO_SOURCE_DIR) / "../../Resources/Graphics";

    if (!fs::exists(pack / "gx00.idx") || !fs::exists(converted)) {
        MESSAGE("no Resources checkout: skipped");
        return;
    }
    LegacyPack lp;
    std::string err;

    REQUIRE(lp.open(pack.string(), err));
    int gx = 0, png = 0, compared = 0;

    for (const PackEntry &e : lp.entries()) {
        gx += e.kind == PackKind::Gx00;
        png += e.kind == PackKind::PngLib;
    }
    CHECK(gx == 13099);
    CHECK(png == 854);
    for (const PackEntry &e : lp.entries()) {
        char name[16];

        snprintf(name, sizeof(name), "%05d.png", e.number);
        if (e.number % 37 != 0 && e.kind == PackKind::Gx00) {
            continue; /* a sample of the gx00 sprites, every pnglib one */
        }
        if (!fs::exists(converted / name) || e.w > 600) {
            continue;
        }
        SDL_Surface *a = lp.load(e, err);
        SDL_Surface *b = SDL_LoadPNG((converted / name).string().c_str());

        REQUIRE(a);
        REQUIRE(b);
        SDL_Surface *b4 = SDL_ConvertSurface(b, SDL_PIXELFORMAT_RGBA32);

        SDL_DestroySurface(b);
        REQUIRE(b4);
        REQUIRE(a->w == b4->w);
        REQUIRE(a->h == b4->h);
        const int tolerance = e.kind == PackKind::Gx00 ? 9 : 3; /* gx00 is RGB565: the originals were 24 bit */
        int bad = 0;

        for (int y = 0; y < a->h; y++) {
            const unsigned char *p = (const unsigned char *)a->pixels + (size_t)y * (size_t)a->pitch;
            const unsigned char *q = (const unsigned char *)b4->pixels + (size_t)y * (size_t)b4->pitch;

            for (int x = 0; x < a->w; x++) {
                if (p[x * 4 + 3] != q[x * 4 + 3]) {
                    bad++;
                } else if (p[x * 4 + 3] > 0) {
                    for (int k = 0; k < 3; k++) {
                        bad += std::abs(p[x * 4 + k] - q[x * 4 + k]) > tolerance;
                    }
                }
            }
        }
        CHECK_MESSAGE(bad * 100 <= a->w * a->h, "sprite ", e.number, " differs in ", bad, " values");
        SDL_DestroySurface(a);
        SDL_DestroySurface(b4);
        compared++;
    }
    CHECK(compared > 300);
}

TEST_CASE("pictures from a pack are imported all or none, with their numbers kept where free")
{
    Scratch s("studio_pack_import_test");
    std::string err;

    fs::create_directories(s.dir / "gfx");
    write_test_png(s.dir / "gfx" / "00001.png", 4, 4, 10);
    SpriteFiles files;

    REQUIRE(files.scan((s.dir / "gfx").string(), err));
    SDL_Surface *a = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *b = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *big = SDL_CreateSurface(NEW_SPRITE_SIZE_MAX + 1, 8, SDL_PIXELFORMAT_RGBA32);
    std::vector<int> made;

    CHECK_FALSE(files.import_surfaces({a, big}, {0, 0}, made, err));
    CHECK_FALSE(fs::exists(s.dir / "gfx" / (std::to_string(FIRST_NEW_SPRITE) + ".png")));
    CHECK(files.import_surfaces({a, b}, {40000, 1}, made, err)); /* 1 is taken: the next free */
    REQUIRE(made.size() == 2);
    CHECK(made[0] == 40000);
    CHECK(made[1] == FIRST_NEW_SPRITE);
    CHECK(fs::exists(s.dir / "gfx" / "40000.png"));
    SDL_DestroySurface(a);
    SDL_DestroySurface(b);
    SDL_DestroySurface(big);
}

TEST_CASE("a pack with a bad index or a cut-short file is read without harm")
{
    Scratch s("studio_pack_bad_test");
    std::string err;
    LegacyPack lp;

    CHECK_FALSE(lp.open((s.dir / "nothing").string(), err));
    CHECK_FALSE(lp.open(s.dir.string(), err)); /* empty folder */

    /* sprite 2: 2 x 1, magenta then red; sprite 3 claims more data than the file has; sprite 4 is 5000 wide */
    int idx[3 * 5] = {};
    const unsigned short px[2] = {0xF81F, 0xF800};

    idx[6] = 2, idx[7] = 1, idx[8] = 0;
    idx[9] = 2, idx[10] = 1, idx[11] = 100;
    idx[12] = 5000, idx[13] = 1, idx[14] = 0;
    std::ofstream(s.dir / "GX00.IDX", std::ios::binary).write((const char *)idx, sizeof(idx));
    std::ofstream(s.dir / "gx00.dat", std::ios::binary).write((const char *)px, sizeof(px));
    REQUIRE(lp.open(s.dir.string(), err));
    REQUIRE(lp.entries().size() == 1);
    SDL_Surface *a = lp.load(lp.entries()[0], err);

    REQUIRE(a);
    const unsigned *p = (const unsigned *)a->pixels;

    CHECK(p[0] == 0);          /* the colour key is clear */
    CHECK(p[1] == 0xff0000ff); /* red, opaque (RGBA32: R in the low byte) */
    SDL_DestroySurface(a);
}

TEST_CASE("ground families: every sprite ground_variant can return is in its family, and only bases have variants")
{
    std::set<int> bases;

    for (const GroundFamily &g : ground_families()) {
        bases.insert(g.base);
        CHECK(g.sprites.front() == g.base);
        for (int roll = 0; roll < 9; roll++) {
            for (int x = 0; x < 3; x++) {
                for (int y = 0; y < 3; y++) {
                    const int got = ground_variant(g.base, x, y, [roll](int n) { return std::min(roll, n - 1); });

                    CHECK(std::count(g.sprites.begin(), g.sprites.end(), got) == 1);
                }
            }
        }
        for (int s : g.sprites) { /* a variant is not a base: painting it stays as it is */
            if (s != g.base) {
                CHECK(ground_variant(s, 0, 0, [](int) { return 1; }) == s);
                CHECK(ground_family_of(s) == &g);
            }
        }
    }
    CHECK(bases == std::set<int>{1003, 542, 551, 133, 142, 170, 704, 950, 959, 16670, 16933});
    CHECK(ground_family_of(1) == nullptr);
    /* the rolls cover the whole family: every sprite of a random family comes out for some roll */
    for (const GroundFamily &g : ground_families()) {
        if (g.at_random) {
            std::set<int> seen;

            for (int roll = 0; roll < 9; roll++) {
                seen.insert(ground_variant(g.base, 0, 0, [roll](int n) { return std::min(roll, n - 1); }));
            }
            CHECK(seen.size() == g.sprites.size());
        }
    }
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

TEST_CASE("sprite names: a sprite is called what the first template that uses it is called")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    SpriteNames names;

    names.build(map);
    int named = 0;

    for (const ItemTemplate &t : map.item_templates) {
        if (const TomlValue *sp = toml_find(t.table, "sprite"); sp && !sp->array.empty() && !t.name.empty()) {
            const int nr = (int)sp->array[0].integer;

            if (nr > 0) {
                CHECK_FALSE(names.of(nr).empty());
                named++;
            }
        }
    }
    CHECK(named > 100);
    CHECK(names.of(0).empty());
    CHECK(names.of(65535).empty());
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

TEST_CASE("item families: a driver belongs to one family, named as the server names it")
{
    const struct {
        int driver;
        ItemFamily family;
        const char *name;
    } rows[] = {{33, ItemFamily::Pentagram, "IDR_PENTAGRAM"},    {6, ItemFamily::Portal, "IDR_TELEPORT"},
                {15, ItemFamily::Portal, "IDR_LABYRINTH"},       {16, ItemFamily::Portal, "IDR_LADDER"},
                {36, ItemFamily::Portal, "IDR_LAB13GATE1"},      {38, ItemFamily::Portal, "IDR_LAB13GATE2"},
                {45, ItemFamily::Portal, "IDR_SEYANPORTAL"},     {46, ItemFamily::Portal, "IDR_TELEPORT3"},
                {47, ItemFamily::Portal, "IDR_ARENAGATE"},       {62, ItemFamily::Portal, "IDR_FLOORPORTAL"},
                {64, ItemFamily::Portal, "IDR_LAB8MONEYSHRINE"}, {9, ItemFamily::Spawner, "IDR_CRYSTAL"},
                {21, ItemFamily::Spawner, "IDR_SPAWN"},          {27, ItemFamily::Spawner, "IDR_SKULL"},
                {29, ItemFamily::Spawner, "IDR_GRAVE"},          {43, ItemFamily::Spawner, "IDR_SPIDERWEB"},
                {50, ItemFamily::Spawner, "IDR_PRISONER"},       {56, ItemFamily::Spawner, "IDR_GREENBALL"}};

    for (const auto &r : rows) {
        CHECK(family_of_driver(r.driver) == r.family);
        bool named = false;

        for (int i = 0; i < driver_info_count; i++) {
            if (driver_info[i].driver == r.driver) {
                named = std::string(driver_info[i].name) == r.name;
            }
        }
        CHECK_MESSAGE(named, r.name);
    }
    CHECK(family_of_driver(0) == ItemFamily::Plain);
    CHECK(family_of_driver(2) == ItemFamily::Plain);
    CHECK(family_of_driver(49) == ItemFamily::Plain); /* the blood pentagram is a different item */
}

TEST_CASE("pentagrams: the level picks the enemies as the server does, the number the bonus")
{
    CHECK(penta_enemies(10) == std::vector<int>{CT_PENTA1ST + 9, CT_PENTA1ST + 10});
    CHECK(penta_enemies(17) == std::vector<int>{CT_PENTA1ST + 17, CT_PENTAICE1ST + 1});
    CHECK(penta_enemies(21) == std::vector<int>{CT_PENTATOP1ST});
    CHECK(penta_enemies(22) == std::vector<int>{CT_PENTATOP1ST + 1});
    CHECK(penta_enemies(23) == std::vector<int>{CT_PENTATOP1ST + 2});
    CHECK(penta_enemies(0) == std::vector<int>{CT_PENTA1ST, CT_PENTA1ST + 1}); /* a rank below 0 is 0 */
    CHECK(penta_enemies(5) == std::vector<int>{CT_PENTA1ST + 4, CT_PENTA1ST + 5, CT_PENTA1ST + 6});
    CHECK(penta_enemies(40) == std::vector<int>{CT_PENTATOP1ST + 3}); /* the top templates stop at +3 */
    CHECK(penta_bonus(10) == 43);
    CHECK(penta_bonus(1) == 1);
}

TEST_CASE("the character template numbers Studio mirrors are the server's")
{
    std::ifstream in(REPO + "/Server/src/core/numbers.h");
    std::string line;
    std::map<std::string, int> found;

    REQUIRE(in);
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string define, name;
        int value = 0;

        if ((ls >> define >> name >> value) && define == "#define") {
            found[name] = value;
        }
    }
    CHECK(found["CT_UNDEAD"] == CT_UNDEAD);
    CHECK(found["CT_SPIDER1ST"] == CT_SPIDER1ST);
    CHECK(found["CT_PENTA1ST"] == CT_PENTA1ST);
    CHECK(found["CT_PENTAICE1ST"] == CT_PENTAICE1ST);
    CHECK(found["CT_PENTATOP1ST"] == CT_PENTATOP1ST);
    CHECK(found["CT_GREENLING1ST"] == CT_GREENLING1ST);
}

TEST_CASE("pentagrams on the real map: every number is used once; their level can be set together in one step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    std::set<int> all, numbers;

    for (size_t i = 0; i < map.items.size(); i++) {
        if (!map.items[i].deleted && family_of(map.items[i].table) == ItemFamily::Pentagram) {
            all.insert((int)i);
            numbers.insert((int)item_slot(map.items[i].table, PENTA_NUMBER));
        }
    }
    CHECK(all.size() > 200);
    CHECK(numbers.size() == all.size());
    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        CHECK(i.text.find("pentagram number") == std::string::npos);
    }
    std::set<int> three(all.begin(), std::next(all.begin(), 3));

    CHECK(ed.set_item_slots(three, PENTA_LEVEL, 7) <= 3);
    for (int i : three) {
        CHECK(item_slot(map.items[(size_t)i].table, PENTA_LEVEL) == 7);
    }
    CHECK(ed.set_item_slots(three, PENTA_LEVEL, 7) == 0); /* already there: no step */
    CHECK(ed.undo());                                     /* one step brings them all back */
    int back = 0;

    for (int i : three) {
        back += item_slot(map.items[(size_t)i].table, PENTA_LEVEL) != 7;
    }
    CHECK(back >= 1);
    /* two with one number are a mistake worth telling */
    const int a = *all.begin(), b = *std::next(all.begin());

    ed.set_item_slots({b}, PENTA_NUMBER, item_slot(map.items[(size_t)a].table, PENTA_NUMBER));
    bool told = false;

    for (const MapIssue &i : check_map(map, nullptr, 100000)) {
        told |= i.text.find("pentagram number") != std::string::npos;
    }
    CHECK(told);
}

TEST_CASE("a rectangle takes only the items of the workspace's family")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int penta = -1;

    for (size_t i = 0; i < map.items.size() && penta < 0; i++) {
        if (!map.items[i].deleted && family_of(map.items[i].table) == ItemFamily::Pentagram) {
            penta = (int)i;
        }
    }
    REQUIRE(penta >= 0);
    const int x = map.items[(size_t)penta].x, y = map.items[(size_t)penta].y;
    SelectMask mask;

    mask.tiles = mask.npcs = false;
    mask.item_family = (int)ItemFamily::Pentagram;
    Selection s = ed.select_rect(x - 20, y - 20, x + 20, y + 20, mask);

    CHECK(s.items.count(penta) == 1);
    for (int i : s.items) {
        CHECK(family_of(map.items[(size_t)i].table) == ItemFamily::Pentagram);
    }
    mask.item_family = (int)ItemFamily::Plain;
    s = ed.select_rect(x - 20, y - 20, x + 20, y + 20, mask);
    CHECK(s.items.count(penta) == 0);
    mask.item_family = -1; /* Move: every family */
    CHECK(ed.select_rect(x, y, x, y, mask).items.count(penta) == 1);
    CHECK(ed.select_at(x, y, mask).items.count(penta) == 1);
    mask.item_family = (int)ItemFamily::Portal;
    CHECK(ed.select_at(x, y, mask).items.count(penta) == 0);
}

TEST_CASE("workspaces: the item workspaces each edit one family; the keys 1..9 and 0 are one workspace each")
{
    CHECK(workspace_info(Workspace::Items).family == ItemFamily::Plain);
    CHECK(workspace_info(Workspace::Pentagrams).family == ItemFamily::Pentagram);
    CHECK(workspace_edits_items(Workspace::Pentagrams));
    CHECK_FALSE(workspace_edits_items(Workspace::Move)); /* Move carries every item but edits none */
    std::set<int> digits;

    for (int i = 0; i < WORKSPACES; i++) {
        const int d = workspace_key_digit((Workspace)i);

        CHECK(d <= 9);
        if (d >= 0) {
            CHECK(digits.insert(d).second);
        }
    }
    TomlTable penta, plain;

    table_set(penta, "driver", int_value(33));
    table_set(plain, "driver", int_value(2));
    CHECK(workspace_takes_item(Workspace::Pentagrams, penta));
    CHECK_FALSE(workspace_takes_item(Workspace::Pentagrams, plain));
    CHECK(workspace_takes_item(Workspace::Items, plain));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, penta));
    CHECK(workspace_takes_item(Workspace::Move, penta)); /* a workspace that edits no items takes them all */
}

TEST_CASE("portals: a destination is read and written in the form the driver keeps it")
{
    TomlTable tele, ladder, shrine, lab, gate;

    table_set(tele, "driver", int_value(6));
    set_item_slot(tele, 0, 94);
    set_item_slot(tele, 1, 207);
    Destination d = destination_of(tele, 10, 10);

    CHECK(d.kind == DestKind::Absolute);
    CHECK(d.x == 94);
    CHECK(d.y == 207);
    CHECK(set_destination(tele, 10, 10, 300, 400));
    CHECK(item_slot(tele, 0) == 300);
    CHECK(item_slot(tele, 1) == 400);
    /* a ladder keeps a signed offset as an unsigned 32 bit number: -10 is 4294967286 */
    table_set(ladder, "driver", int_value(16));
    set_item_slot(ladder, 0, 4294967286LL);
    set_item_slot(ladder, 1, 6);
    d = destination_of(ladder, 834, 391);
    CHECK(d.kind == DestKind::Relative);
    CHECK(d.x == 824);
    CHECK(d.y == 397);
    CHECK(set_destination(ladder, 834, 391, 800, 380));
    CHECK(item_slot(ladder, 0) == (int64_t)(uint32_t)-34);
    CHECK(item_slot(ladder, 1) == (int64_t)(uint32_t)-11);
    d = destination_of(ladder, 834, 391);
    CHECK(d.x == 800);
    CHECK(d.y == 380);
    /* the lab 8 shrine keeps it in the slots after its price */
    table_set(shrine, "driver", int_value(64));
    set_item_slot(shrine, 0, 5000);
    CHECK(set_destination(shrine, 1, 1, 33, 44));
    CHECK(item_slot(shrine, 0) == 5000);
    CHECK(item_slot(shrine, 1) == 33);
    CHECK(item_slot(shrine, 2) == 44);
    /* a portal that solves a lab, and the gates, are decided by the server's code */
    table_set(lab, "driver", int_value(6));
    set_item_slot(lab, 2, 3);
    CHECK(destination_of(lab, 1, 1).kind == DestKind::LabExam);
    CHECK_FALSE(set_destination(lab, 1, 1, 5, 5));
    table_set(gate, "driver", int_value(36));
    CHECK(destination_of(gate, 1, 1).kind == DestKind::Server);
    CHECK_FALSE(set_destination(gate, 1, 1, 5, 5));
}

TEST_CASE("portals on the real map: holes find their ladders, floor tiles their ladders, every kind is told")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<Link> links = portal_links(map);
    int ladders = 0, paired_ladders = 0, floor_tiles = 0, paired_floor = 0, traps = 0;

    CHECK(links.size() == 226);
    for (const Link &l : links) {
        const PlacedItem &p = map.items[(size_t)l.item];
        const int64_t d = table_int(p.table, "driver");

        if (d == 16) {
            ladders++;
            paired_ladders += !l.returns.empty();
            CHECK(l.group != LinkGroup::Server);
        }
        if (p.name.rfind("Portal: floor tile", 0) == 0) {
            floor_tiles++;
            paired_floor += !l.partners.empty();
            CHECK(l.group == LinkGroup::Disguised);
        }
        if (d == 62) {
            traps++;
            CHECK(l.group == LinkGroup::FloorTrap);
        }
        if (d == 15 || d == 36 || d == 38 || d == 47) {
            CHECK(l.group == LinkGroup::Server);
            CHECK(l.returns.empty());
        }
        if (l.dest.kind == DestKind::LabExam) {
            CHECK(l.group == LinkGroup::Server);
        }
    }
    CHECK(ladders == 79);
    CHECK(paired_ladders >= 70); /* the lab 10 traps and one outlaw ladder lead to nothing near */
    CHECK(floor_tiles >= 28);
    CHECK(paired_floor == floor_tiles);
    CHECK(traps == 9);
    /* all groups but the paid one have members, and the two-way ones lead back to each other */
    int seen[LINK_GROUPS] = {};

    for (const Link &l : links) {
        seen[(int)l.group]++;
        for (int r : l.returns) {
            const Link *back = nullptr;

            for (const Link &o : links) {
                back = o.item == r ? &o : back;
            }
            REQUIRE(back);
            CHECK(std::abs(map.items[(size_t)back->item].x - l.dest.x) <= PAIR_RADIUS);
        }
    }
    for (int g = 0; g < LINK_GROUPS; g++) {
        CHECK(seen[g] > 0);
    }
}

TEST_CASE("portals on the real map: a way back round through further rooms counts")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<Link> links = portal_links(map);
    bool seen = false;

    for (const Link &l : links) {
        const PlacedItem &p = map.items[(size_t)l.item];

        const bool one_kind = l.returns.empty() || l.round.empty();

        CHECK(one_kind);
        CHECK(l.problem != LinkProblem::NoReturn); /* every one on the map was followed home, or to a lab's exam */
        if (p.x == 368 && p.y == 233) {            /* Gargoyle's Nest: nothing where it lands leads straight back */
            seen = true;
            CHECK(l.returns.empty());
            CHECK_FALSE(l.round.empty());
            CHECK(l.problem == LinkProblem::None);
        }
    }
    CHECK(seen);
}

TEST_CASE("portals: a landing tile is free, next to the place asked for, and never the place itself")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    int lx = 0, ly = 0;

    REQUIRE(landing_next_to(map, 700, 700, lx, ly));
    CHECK(std::abs(lx - 700) <= 2);
    CHECK(std::abs(ly - 700) <= 2);
    const bool itself = lx == 700 && ly == 700;
    CHECK_FALSE(itself);
    CHECK_FALSE(tile_blocks(map, lx, ly));
    /* walls all around: nothing to land on */
    Editor ed(map);
    Tile wall = map.at(701, 700);

    wall.flags |= 1;
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (dx || dy) {
                map.tiles[(size_t)(700 + dx) + (size_t)(700 + dy) * MAP_SIZE].flags |= 1;
            }
        }
    }
    CHECK_FALSE(landing_next_to(map, 700, 700, lx, ly));
    CHECK(tile_blocks(map, -1, 5));
}

TEST_CASE("portals: moving a ladder keeps where it leads; moving a portal keeps its absolute destination")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int ladder = -1, portal = -1;

    for (const Link &l : portal_links(map)) {
        const int64_t d = table_int(map.items[(size_t)l.item].table, "driver");

        if (d == 16 && ladder < 0 && l.problem == LinkProblem::None) {
            ladder = l.item;
        }
        if (d == 46 && portal < 0) {
            portal = l.item;
        }
    }
    REQUIRE(ladder >= 0);
    REQUIRE(portal >= 0);
    for (int item : {ladder, portal}) {
        const PlacedItem &p = map.items[(size_t)item];
        const Destination before = destination_of(p.table, p.x, p.y);
        int nx = 0, ny = 0;

        for (int d = 3; d < 40 && !nx; d++) { /* a free tile some way off */
            if (map.item_at(p.x + d, p.y) < 0 && !tile_blocks(map, p.x + d, p.y)) {
                nx = p.x + d;
                ny = p.y;
            }
        }
        REQUIRE(nx > 0);
        REQUIRE(ed.move_item(item, nx, ny, err));
        const Destination after = destination_of(map.items[(size_t)item].table, nx, ny);

        CHECK(after.x == before.x);
        CHECK(after.y == before.y);
        CHECK(ed.undo());
        const Destination back = destination_of(map.items[(size_t)item].table, p.x, p.y);

        CHECK(back.x == before.x);
        CHECK(back.y == before.y);
    }
}

namespace {

int template_index(const MapData &map, int number)
{
    for (size_t i = 0; i < map.item_templates.size(); i++) {
        if (map.item_templates[i].number == number) {
            return (int)i;
        }
    }
    return -1;
}

} // namespace

TEST_CASE("guided portals: two ends lead to each other in one undo step; one way leads to the clicked tile")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const size_t items_before = map.items.size();
    const int magic = template_index(map, 179), hole = template_index(map, 248), ladder = template_index(map, 246);

    REQUIRE(magic >= 0);
    REQUIRE(hole >= 0);
    REQUIRE(ladder >= 0);
    /* the magic portal pair */
    const int a = ed.add_portal(magic, 700, 700, magic, 712, 703, err);

    REQUIRE(a >= 0);
    const int b = map.item_at(712, 703);

    REQUIRE(b >= 0);
    CHECK(map.item_at(700, 700) == a);
    Destination da = destination_of(map.items[(size_t)a].table, 700, 700);
    Destination db = destination_of(map.items[(size_t)b].table, 712, 703);

    CHECK(std::abs(da.x - 712) <= 2);
    CHECK(std::abs(da.y - 703) <= 2);
    CHECK(std::abs(db.x - 700) <= 2);
    CHECK(std::abs(db.y - 700) <= 2);
    CHECK_FALSE(tile_blocks(map, da.x, da.y));
    CHECK_FALSE(tile_blocks(map, db.x, db.y));
    bool each_leads_back = false;

    for (const Link &l : portal_links(map)) {
        if (l.item == a) {
            each_leads_back = l.returns.size() == 1 && l.returns[0] == b && l.problem == LinkProblem::None;
        }
    }
    CHECK(each_leads_back);
    CHECK(ed.undo()); /* both ends go in one step */
    CHECK(map.item_at(700, 700) < 0);
    CHECK(map.item_at(712, 703) < 0);
    CHECK(ed.redo());
    CHECK(map.item_at(700, 700) >= 0);
    CHECK(map.item_at(712, 703) >= 0);
    CHECK(ed.undo());
    /* a hole and a ladder keep the step from themselves */
    const int h = ed.add_portal(hole, 700, 700, ladder, 712, 703, err);

    REQUIRE(h >= 0);
    const Destination hd = destination_of(map.items[(size_t)h].table, 700, 700);

    CHECK(hd.kind == DestKind::Relative);
    CHECK(std::abs(hd.x - 712) <= 2);
    CHECK(std::abs(hd.y - 703) <= 2);
    CHECK(ed.undo());
    /* one way: the second click is where it leads, nothing else is placed */
    const int one = ed.add_portal(magic, 700, 700, -1, 650, 640, err);

    REQUIRE(one >= 0);
    const Destination od = destination_of(map.items[(size_t)one].table, 700, 700);

    CHECK(od.x == 650);
    CHECK(od.y == 640);
    CHECK(map.item_at(650, 640) < 0);
    CHECK(ed.undo());
    (void)items_before;
}

TEST_CASE("spawners: a new mine skull has no walls and a new crystal a group of its own")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int skull = template_index(map, 443), crystal = template_index(map, 174);

    REQUIRE(skull >= 0);
    REQUIRE(crystal >= 0);
    const int a = ed.add_item(skull, 700, 700, err);

    REQUIRE(a >= 0);
    CHECK(mine_wall_tiles(map.items[(size_t)a].table).empty());
    CHECK(item_slot(map.items[(size_t)a].table, 0) == item_slot(map.item_templates[(size_t)skull].table, 0));
    const int b = ed.add_item(crystal, 702, 700, err), c = ed.add_item(crystal, 704, 700, err);

    REQUIRE(b >= 0);
    REQUIRE(c >= 0);
    const int64_t group = item_slot(map.items[(size_t)b].table, 0);

    CHECK(item_slot(map.items[(size_t)c].table, 0) == group + 1);
    for (const Npc &n : map.npcs) {
        CHECK(table_int(n.table, "group") != group);
    }
}

TEST_CASE("add a new spawner: a draft from a green ball becomes a rock that spawns golems")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);

    /* every kind has a template to start from */
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);

    for (int k = 0; k < count; k++) {
        CHECK_FALSE(bases_of_driver(map, kinds[k].driver).empty());
    }
    TomlTable rock = spawner_draft(map, bases_of_driver(map, driver::GREENBALL)[0]);

    CHECK(draft_problems(map, rock).empty());
    set_draft_text(rock, "", "");
    CHECK(draft_problems(map, rock).size() == 1); /* it needs a name */
    set_draft_text(rock, "Odd Rock", "A rock. It hums.");
    CHECK(table_string(rock, "reference") == "odd rock");
    CHECK(draft_blocks(rock));
    set_draft_blocks(rock, false);
    CHECK_FALSE(draft_blocks(rock));
    set_chosen_templates(rock, {323, 460, 461, 462});
    CHECK(chosen_templates(rock) == std::vector<int>{323, 460, 461}); /* a nest has three choice slots */
    set_item_slot(rock, 7, 2);
    set_item_slot(rock, 8, 60);
    const int made = ed.add_item_template(rock, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    const TomlTable &t = map.items[(size_t)placed].table;

    CHECK(table_string(t, "name") == "Odd Rock");
    CHECK(item_slot(t, 4) == 323);
    CHECK(item_slot(t, 7) == 2);
    CHECK(item_slot(t, 8) == 60);
    /* what only a spawner in use holds is not taken over */
    const TomlTable skull = spawner_draft(map, bases_of_driver(map, driver::SKULL)[0]);

    CHECK(mine_wall_tiles(skull).empty());
}

TEST_CASE("add new loot: a draft of every kind, and a treasure chest with its own list")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int count = 0;
    const LootKind *kinds = loot_kinds(count);

    for (int k = 0; k < count; k++) {
        CAPTURE(kinds[k].name);
        const std::vector<int> bases = bases_of_driver(map, kinds[k].driver);

        REQUIRE_FALSE(bases.empty());
        CHECK(loot_walls(loot_draft(map, bases[0])).empty());
    }
    TomlTable chest = loot_draft(map, bases_of_driver(map, driver::TREASURECHEST)[0]);

    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    set_item_slot(chest, 0, 57);
    for (size_t s = 1; s < ITEM_SLOTS; s++) {
        set_item_slot(chest, s, 0);
    }
    CHECK(loot_draft_problems(map, chest).empty());
    set_draft_text(chest, "", "");
    CHECK(loot_draft_problems(map, chest).size() == 1); /* it needs a name */
    set_draft_text(chest, "Odd Chest", "A chest. It ticks.");
    const int made = ed.add_item_template(chest, err);

    REQUIRE(made >= 0);
    const int placed = ed.add_item(made, 700, 700, err);

    REQUIRE(placed >= 0);
    CHECK(table_string(map.items[(size_t)placed].table, "name") == "Odd Chest");
    CHECK(pool_templates(map.items[(size_t)placed].table) == std::vector<int>{57});
}

TEST_CASE("add a new item: every type has templates to start from, and a draft of each can be placed")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const std::vector<std::vector<int>> bases = item_type_bases(map);

    REQUIRE(bases.size() == item_types().size());
    for (size_t k = 0; k < bases.size(); k++) {
        const ItemType &type = item_types()[k];

        CAPTURE(type.name);
        REQUIRE_FALSE(bases[k].empty());
        for (int i : bases[k]) {
            CHECK(family_of(map.item_templates[(size_t)i].table) == ItemFamily::Plain);
        }
        for (const TypeField &f : type.fields) {
            CHECK(map.item_schema.index_of(f.key) >= 0);
        }
        TomlTable draft = plain_draft(map, bases[k][0]);

        set_draft_text(draft, "Odd Thing", "A thing.");
        CHECK(plain_problems(map, type, draft).empty());
        const int made = ed.add_item_template(draft, err);

        REQUIRE(made >= 0);
        CHECK(ed.add_item(made, 700 + (int)k, 700, err) >= 0);
    }
}

TEST_CASE("add a new item: scenery with a look text is a decoration")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<std::vector<int>> bases = item_type_bases(map);
    bool found = false;

    for (size_t k = 0; k < bases.size(); k++) {
        if (std::string(item_types()[k].name) != "Decoration") {
            continue;
        }
        for (int i : bases[k]) {
            found |= map.item_templates[(size_t)i].number == 484; /* Skeleton in Chains */
        }
    }
    CHECK(found);
}

TEST_CASE("add a new item: what a draft leaves behind, and a door with a key that is not there")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<std::vector<int>> bases = item_type_bases(map);

    for (size_t k = 0; k < bases.size(); k++) {
        const ItemType &type = item_types()[k];

        if (std::string(type.name) != "Door") {
            continue;
        }
        TomlTable door = plain_draft(map, bases[k][0]);

        table_set(door, "current_damage", int_value(5));
        set_item_slot(door, 0, 4000000);
        CHECK(plain_problems(map, type, door).empty()); /* 65500 and above: no key opens it */
        set_item_slot(door, 0, 4540);
        CHECK(plain_problems(map, type, door).size() == 1);
    }
    TomlTable used = map.item_templates[(size_t)bases[0][0]].table;

    table_set(used, "current_damage", int_value(5));
    map.item_templates[(size_t)bases[0][0]].table = used;
    CHECK_FALSE(table_find(plain_draft(map, bases[0][0]), "current_damage"));
}

TEST_CASE("add a new NPC: every role has characters to start from, and the strength scales them")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<std::vector<int>> bases = npc_role_bases(map);

    REQUIRE(bases.size() == npc_roles().size());
    for (size_t k = 0; k < bases.size(); k++) {
        const NpcRole &role = npc_roles()[k];

        CAPTURE(role.name);
        REQUIRE_FALSE(bases[k].empty());
        for (const TypeField &f : role.fields) {
            CHECK(map.npc_schema.index_of(f.key) >= 0);
        }
        const TomlTable draft = npc_draft(map, bases[k][0]);

        CHECK_FALSE(table_find(draft, "x"));
        CHECK((table_int(draft, "flags") & 16) == 0);
        const int own = npc_level(draft);

        /* at its own level nothing changes */
        RecordFile unchanged, original;

        unchanged.table = scale_npc(draft, own);
        original.table = draft;
        CHECK(record_text(unchanged) == record_text(original));
        const TomlTable strong = scale_npc(draft, std::min(own * 2, MAX_NPC_LEVEL));

        CHECK(npc_level(strong) > own);
        CHECK(table_int(strong, "points_tot") >= table_int(draft, "points_tot"));
        const TomlValue *skills = table_find(draft, "skill"), *raised = table_find(strong, "skill");

        REQUIRE(skills);
        REQUIRE(raised);
        for (size_t s = 0; s < skills->array.size(); s++) {
            const long long was = (long long)skills->array[s].array[0].integer;
            const long long is = (long long)raised->array[s].array[0].integer;

            CHECK(is <= 250);
            CHECK((was == 0) == (is == 0));
        }
    }
}

TEST_CASE("add a new NPC: the template is off the map, placing it makes an NPC, undo takes both back")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    TomlTable draft = npc_draft(map, npc_role_bases(map)[0][0]);

    set_npc_text(draft, "Odd Beast", "A beast.");
    CHECK(npc_problems(npc_roles()[0], draft).empty());
    const int made = ed.add_char_template(draft, err);

    REQUIRE(made >= 0);
    CHECK(map.npcs[(size_t)made].name == "Odd Beast");
    CHECK_FALSE(map.npcs[(size_t)made].on_map());
    CHECK((map.npcs[(size_t)made].flags() & 16) == 0);
    const int number = map.npcs[(size_t)made].number;
    const int placed = ed.add_npc(made, 560, 560, err);

    REQUIRE(placed >= 0);
    CHECK(map.npcs[(size_t)placed].number == number + 1);
    CHECK(map.npcs[(size_t)placed].on_map());
    Scratch s("studio_npc_wizard");
    int written = 0;

    REQUIRE(ed.save(s.dir.string(), err, written));
    CHECK(fs::exists(s.dir / "char_templates" / content_file_name(4, number, "Odd Beast")));
    CHECK(ed.undo());
    CHECK(ed.undo());
    CHECK(map.npcs[(size_t)made].deleted);
}

TEST_CASE("add a new portal: an end with a look of its own is still a portal that can be placed as a pair")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int magic = template_index(map, 179);

    REQUIRE(magic >= 0);
    TomlTable own = map.item_templates[(size_t)magic].table;

    set_draft_text(own, "Odd Portal", "A portal. It leans.");
    const int made = ed.add_item_template(own, err);

    REQUIRE(made >= 0);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const int first = ed.add_portal(made, 700, 700, magic, 712, 703, err);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "Odd Portal");
}

TEST_CASE("guided portals: a bad request changes nothing and says why")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    REQUIRE(free_tile(map, 700, 700));
    REQUIRE(free_tile(map, 712, 703));
    const int magic = template_index(map, 179), lab_portal = template_index(map, 24), plain = template_index(map, 5);
    const size_t before = map.items.size();
    const bool was_dirty = ed.dirty();

    REQUIRE(magic >= 0);
    REQUIRE(lab_portal >= 0);
    REQUIRE(plain >= 0);
    CHECK(ed.add_portal(plain, 700, 700, -1, 650, 640, err) == -1); /* a candle is no portal */
    CHECK_FALSE(err.empty());
    CHECK(ed.add_portal(lab_portal, 700, 700, -1, 650, 640, err) == -1); /* the server decides where it leads */
    CHECK(ed.add_portal(magic, 700, 700, magic, 700, 700, err) == -1);
    CHECK(err == "the two ends need two tiles");
    CHECK(ed.add_portal(magic, 700, 700, -1, 0, 0, err) == -1); /* tile 0,0 is not on the map */
    CHECK(ed.add_portal(magic, 0, 0, -1, 650, 640, err) == -1);
    CHECK(ed.add_portal(-1, 700, 700, -1, 650, 640, err) == -1);
    /* walls all round the second end: nobody could arrive there */
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            if (dx || dy) {
                map.tiles[(size_t)(712 + dx) + (size_t)(703 + dy) * MAP_SIZE].flags |= 1;
            }
        }
    }
    CHECK(ed.add_portal(magic, 700, 700, magic, 712, 703, err) == -1);
    CHECK(err.find("no free tile") != std::string::npos);
    CHECK(map.items.size() == before);
    CHECK(map.item_at(700, 700) < 0);
    CHECK(ed.dirty() == was_dirty);
    CHECK_FALSE(ed.undo()); /* nothing was recorded */
}

TEST_CASE("spawners: each kind names its slots as the server uses them; positions are x + y * 1024")
{
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);

    CHECK(count == 7);
    for (int i = 0; i < count; i++) {
        CHECK(family_of_driver(kinds[i].driver) == ItemFamily::Spawner);
        CHECK(spawner_kind(kinds[i].driver) == &kinds[i]);
        for (int s = 0; s < kinds[i].slot_count; s++) {
            CHECK(kinds[i].slots[s].slot >= 0);
            CHECK(kinds[i].slots[s].slot < 10);
        }
    }
    CHECK(spawner_kind(2) == nullptr);
    CHECK(decode_position(encode_position(733, 60)).first == 733);
    CHECK(decode_position(encode_position(733, 60)).second == 60);
    CHECK(encode_position(733, 60) == 62173); /* the red skull's first mine wall in the content */
    TomlTable grave, web, ball, skull;

    table_set(grave, "driver", int_value(29));
    table_set(web, "driver", int_value(43));
    table_set(ball, "driver", int_value(56));
    set_item_slot(ball, 0, 2);
    table_set(skull, "driver", int_value(27));
    set_item_slot(skull, 1, 324);
    set_item_slot(skull, 3, 62173);
    set_item_slot(skull, 4, 51942);
    CHECK(spawned_templates(grave) == std::vector<int>{CT_UNDEAD});
    CHECK(spawned_templates(web) == std::vector<int>{CT_SPIDER1ST, CT_SPIDER1ST + 1, CT_SPIDER1ST + 2});
    CHECK(spawned_templates(ball) == std::vector<int>{CT_GREENLING1ST + 2});
    CHECK(spawned_templates(skull) == std::vector<int>{324});
    /* named templates replace the built-in ones, on the kinds where the server has built-in ones */
    set_chosen_templates(web, {7, 9});
    CHECK(chosen_templates(web) == std::vector<int>{7, 9});
    CHECK(spawned_templates(web) == std::vector<int>{7, 9});
    set_chosen_templates(web, {});
    CHECK(spawned_templates(web).front() == CT_SPIDER1ST);
    set_item_slot(skull, CHOICE_FIRST_SLOT, 9); /* a mine skull's slot 4 is a mine wall, not a template */
    CHECK(chosen_templates(skull).empty());
    CHECK(mine_wall_tiles(skull).size() == 2);
    CHECK(mine_wall_tiles(grave).empty());
}

TEST_CASE("spawners on the real map: what they call up exists, a skull's group is its character's group")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    int count = 0;
    const SpawnerKind *kinds = spawner_kinds(count);
    std::map<int, int> per_driver;
    int skulls_with_walls = 0, skull_walls = 0, huge_skull_places = 0;

    for (const PlacedItem &p : map.items) {
        if (p.deleted || family_of(p.table) != ItemFamily::Spawner) {
            continue;
        }
        const int d = (int)table_int(p.table, "driver");

        per_driver[d]++;
        for (const std::string &why : spawner_problems(map, p.table)) {
            CHECK_MESSAGE(false, p.name << " at " << p.x << "," << p.y << ": " << why);
        }
        if (d == 27) {
            const auto walls = mine_wall_tiles(p.table);

            skulls_with_walls += !walls.empty();
            for (const auto &w : walls) {
                skull_walls += mine_wall_stands(map, w.first, w.second);
            }
        }
        int x, y;

        huge_skull_places += d == 21 && spawn_place(map, p.table, x, y);
        for (int nr : spawned_templates(p.table)) {
            CHECK(char_template(map, nr) != nullptr);
        }
    }
    for (int i = 0; i < count; i++) {
        CHECK(per_driver[kinds[i].driver] > 0);
    }
    CHECK(per_driver[29] == 142);
    CHECK(skulls_with_walls == per_driver[27]);
    CHECK(skull_walls >= 6); /* all but a wall mined away when the content was dumped */
    CHECK(huge_skull_places == 1);
}

TEST_CASE("spawners: problems are told in words")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    TomlTable skull, spawn;

    table_set(skull, "driver", int_value(27));
    set_item_slot(skull, 0, 99);   /* a group nobody is in */
    set_item_slot(skull, 1, 324);  /* the gargoyle: group 17 */
    set_item_slot(skull, 3, 1025); /* a mine wall where none stands */
    const std::vector<std::string> said = spawner_problems(map, skull);

    REQUIRE(said.size() == 1); /* a mine wall that is not standing is the content's snapshot of a mined wall */
    CHECK(said[0].find("group 17, not 99") != std::string::npos);
    CHECK_FALSE(mine_wall_stands(map, 1, 1));
    table_set(spawn, "driver", int_value(21));
    set_item_slot(spawn, 2, 4000); /* no such character template */
    CHECK(spawner_problems(map, spawn).size() == 2);
}

TEST_CASE("loot: each kind names how it hands out items; the families stay apart")
{
    int count = 0;
    const LootKind *kinds = loot_kinds(count);

    CHECK(count == 7);
    for (int i = 0; i < count; i++) {
        CHECK(family_of_driver(kinds[i].driver) == ItemFamily::Loot);
    }
    CHECK(family_of_driver(driver::SKULL) == ItemFamily::Spawner);
    CHECK(family_of_driver(driver::TELEPORT) == ItemFamily::Portal);
    CHECK(family_of_driver(2) == ItemFamily::Plain); /* doors */
    CHECK(loot_kind(driver::TREASURECHEST)->mode == LootMode::Pool);
    CHECK(loot_kind(driver::WATERPOT)->needs_slot == 1);
    CHECK(loot_kind(driver::PERSONALCHEST)->personal_slot == 1);
    CHECK(loot_kind(9) == nullptr);
}

TEST_CASE("loot: prizes and chances")
{
    TomlTable chest;

    set_item_slot(chest, 0, 57);
    set_item_slot(chest, 1, 100);
    set_item_slot(chest, 2, 100);
    set_item_slot(chest, 3, 0);
    table_set(chest, "driver", int_value(driver::TREASURECHEST));
    CHECK(pool_templates(chest).size() == 3);
    const std::vector<Prize> p = prizes(chest);

    REQUIRE(p.size() == 2);
    CHECK(p[0].item == 100); /* two of three entries: most likely first */
    CHECK(p[0].chance == doctest::Approx(2.0 / 3));
    CHECK(!p[0].random_stats);
    CHECK(p[1].item == 57);
    CHECK(p[1].random_stats); /* a bronze helmet from a chest */

    TomlTable gold;

    table_set(gold, "driver", int_value(driver::GOLDCHEST));
    set_item_slot(gold, 0, 50);
    CHECK(prizes(gold).size() == 1);
    CHECK(prizes(gold)[0].type == Prize::Type::Gold);
    CHECK(prizes(gold)[0].gold == 50);

    /* a treasure chest's slots 1..9 are items, not mine walls; a flower's are positions */
    CHECK(loot_walls(chest).empty());
    TomlTable flower;

    table_set(flower, "driver", int_value(driver::CREATEITEM));
    set_item_slot(flower, 0, 449);
    set_item_slot(flower, 1, 74553);
    CHECK(loot_walls(flower).size() == 1);
}

TEST_CASE("loot on the real map: what it hands out exists")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    size_t by_driver[70] = {};
    size_t bad = 0;

    for (const PlacedItem &it : map.items) {
        if (it.deleted || family_of(it.table) != ItemFamily::Loot) {
            continue;
        }
        by_driver[(size_t)table_int(it.table, "driver")]++;
        double sum = 0;

        for (const Prize &p : prizes(it.table)) {
            sum += p.chance;
        }
        CHECK(sum == doctest::Approx(1.0));
        for (const std::string &w : loot_problems(map, it.table)) {
            INFO(it.name << ": " << w);
            CHECK(false);
            break;
        }
        bad += !loot_problems(map, it.table).empty();
    }
    CHECK(by_driver[driver::CREATEITEM] == 406);
    CHECK(by_driver[driver::TREASURECHEST] == 85);
    CHECK(by_driver[driver::GOLDCHEST] == 14);
    CHECK(by_driver[driver::PERSONALCHEST] == 6);
    CHECK(by_driver[driver::ATTACKTRIGGER] == 5);
    CHECK(by_driver[driver::WATERPOT] == 2);
    CHECK(by_driver[driver::STONESWORD] == 1);
    INFO("loot items with a problem: " << bad);
    CHECK(bad == 0);
}

namespace {
/* the first tile at which the room of a shrine facing f can be built on the real map (nothing stands in it) */
bool free_room(const MapData &map, Facing f, int &fx, int &fy)
{
    const ShrineStamp stamp = shrine_stamp(f);

    for (int y = 600; y < 700; y += 3) {
        for (int x = 600; x < 700; x += 3) {
            if (shrine_blocked(map, stamp, x, y).empty()) {
                fx = x;
                fy = y;
                return true;
            }
        }
    }
    return false;
}
} // namespace

TEST_CASE("poles: a bit of the 128 each, the legacy names, and what a player gets")
{
    TomlTable t;

    CHECK(pole_bit(t) == -1);
    for (int bit : {0, 5, 31, 32, 63, 64, 100, 127}) {
        set_pole_bit(t, bit);
        CHECK(pole_bit(t) == bit);
    }
    set_item_slot(t, 0, 3);
    CHECK(pole_bit(t) == -2);
    CHECK(pole_name(11) == "Explotation Point 2048");
    CHECK(pole_name(32 + 10) == "Explotation Point 0/1024");
    CHECK(pole_name(64 + 5) == "Explotation Point 0/0/32");
    CHECK(pole_least(1000) == 500);
    CHECK(pole_most(1000) > pole_least(1000));
}

TEST_CASE("poles on the real map: every one has a bit of its own and gives experience")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<PoleInfo> all = poles(map);

    CHECK(all.size() == 77);
    for (const PoleInfo &p : all) {
        INFO(map.items[(size_t)p.item].name << " " << pole_problem_text(p.problem));
        CHECK(p.problem == PoleProblem::None);
        CHECK(p.exp > 0);
    }
    const int free_bit = next_free_pole_bit(map);

    CHECK(free_bit >= 0);
    for (const PoleInfo &p : all) {
        CHECK(p.bit != free_bit);
    }
}

TEST_CASE("a new pole gets the next free bit, its legacy name and its experience, as one undo step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const size_t items = map.items.size(), templates = map.item_templates.size();
    const int bit = next_free_pole_bit(map);
    int fx = 0, fy = 0;

    REQUIRE(free_room(map, Facing::North, fx, fy));
    const int made = ed.add_pole(fx, fy, 12345, err);

    REQUIRE(made >= 0);
    const PlacedItem &it = map.items[(size_t)made];

    CHECK(it.x == fx);
    CHECK(pole_bit(it.table) == bit);
    CHECK(pole_exp(it.table) == 12345);
    CHECK(it.name == pole_name(bit));
    CHECK(family_of(it.table) == ItemFamily::Pole);
    CHECK(map.item_templates.size() == templates + 1);
    CHECK(table_int(it.table, "temp") == map.item_templates.back().number);
    CHECK(pole_bit(map.item_templates.back().table) == bit);
    for (const PoleInfo &p : poles(map)) {
        CHECK(p.problem == PoleProblem::None);
    }
    CHECK(next_free_pole_bit(map) != bit);
    CHECK(ed.add_pole(fx, fy, 100, err) < 0); /* the tile is taken */
    CHECK(ed.add_pole(fx + 1, fy, 0, err) < 0);
    CHECK(ed.undo());
    CHECK(map.item_at(fx, fy) < 0);
    CHECK(next_free_pole_bit(map) == bit);
    CHECK(map.items.size() == items + 1 + 0); /* the item stays as a deleted placeholder after the undo */
}

TEST_CASE("shrines: the room is the measured one, turned to each side")
{
    for (int f = 0; f < FACINGS; f++) {
        const ShrineStamp s = shrine_stamp((Facing)f);
        const bool across = f == (int)Facing::North || f == (int)Facing::South;

        INFO(facing_name((Facing)f));
        CHECK(s.tiles.size() == 42);
        CHECK(s.x1 - s.x0 + 1 == (across ? 7 : 6));
        CHECK(s.y1 - s.y0 + 1 == (across ? 6 : 7));
        int shrine = 0, doors = 0, candles = 0;

        for (const ShrineItem &i : s.items) {
            shrine += i.role == ShrineItem::Role::Shrine;
            doors += i.role == ShrineItem::Role::Door;
            candles += i.role == ShrineItem::Role::Candle;
            if (i.role == ShrineItem::Role::Shrine) {
                const bool on_it = i.dx == 0 && i.dy == 0;

                CHECK(on_it);
            }
            if (i.role == ShrineItem::Role::Door) { /* in the middle of the wall the shrine's back is turned from */
                CHECK(std::abs(i.dx) + std::abs(i.dy) == 4);
                const bool straight = i.dx == 0 || i.dy == 0;

                CHECK(straight);
            }
            if (i.role == ShrineItem::Role::Candle) {
                CHECK(std::abs(i.dx) + std::abs(i.dy) == 2);
            }
        }
        CHECK(shrine == 1);
        CHECK(doors == 1);
        CHECK(candles == 2);
        size_t walls = 0, floors = 0;

        for (const ShrineTile &t : s.tiles) {
            walls += t.fsprite == SHRINE_WALL;
            floors += t.sprite == SHRINE_FLOOR;
        }
        CHECK(walls == 21);
        CHECK(floors == 21); /* the 5 by 4 floor and the doorway */
    }
    /* the door is on the side named, the back wall on the other */
    auto door_of = [](Facing f) {
        for (const ShrineItem &i : shrine_stamp(f).items) {
            if (i.role == ShrineItem::Role::Door) {
                return std::make_pair(i.dx, i.dy);
            }
        }
        return std::make_pair(99, 99);
    };
    CHECK(door_of(Facing::North) == std::make_pair(0, -4));
    CHECK(door_of(Facing::South) == std::make_pair(0, 4));
    CHECK(door_of(Facing::West) == std::make_pair(-4, 0));
    CHECK(door_of(Facing::East) == std::make_pair(4, 0));
    CHECK(shrine_stamp(Facing::North).y1 == 1);
    CHECK(shrine_stamp(Facing::South).y0 == -1);
    CHECK(shrine_stamp(Facing::West).x1 == 1);
    CHECK(shrine_stamp(Facing::East).x0 == -1);
}

TEST_CASE("the real shrines: 20 of them, each with a bit of its own, and the room is the one they stand in")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    const std::vector<ShrineInfo> all = shrines(map);

    CHECK(all.size() == 20);
    uint32_t seen = 0;

    for (const ShrineInfo &s : all) {
        INFO(map.items[(size_t)s.item].name << " " << shrine_problem_text(s.problem));
        CHECK(s.problem == ShrineProblem::None);
        CHECK(s.bit >= 0);
        seen |= 1u << s.bit;
    }
    CHECK(seen == (1u << 20) - 1);
    CHECK(next_free_shrine_bit(map) == 21);
    /* the stamp of the facing the shrine has matches the tiles round every real shrine whose room is complete */
    size_t matching = 0;

    for (const ShrineInfo &s : all) {
        const PlacedItem &it = map.items[(size_t)s.item];

        for (int f = 0; f < FACINGS; f++) {
            bool same = true;

            for (const ShrineTile &t : shrine_stamp((Facing)f).tiles) {
                const Tile &tile = map.at(it.x + t.dx, it.y + t.dy);

                same = same && tile.fsprite == t.fsprite && (t.sprite == 0 || tile.sprite == t.sprite);
            }
            matching += same;
        }
    }
    INFO("rooms like the stamp: " << matching);
    CHECK(matching >= 12); /* the others are 3 or 5 deep, or have something else in their walls */
}

TEST_CASE("a new shrine builds its room, gets the next bit and a template of its own, as one undo step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    for (int f = 0; f < FACINGS; f++) {
        Editor ed(map);
        int fx = 0, fy = 0;

        REQUIRE(free_room(map, (Facing)f, fx, fy));
        const std::vector<Tile> before = map.tiles;
        const size_t templates = map.item_templates.size();
        const int made = ed.add_shrine((Facing)f, fx, fy, "Shrine in Testland", err);

        INFO(facing_name((Facing)f) << ": " << err);
        REQUIRE(made >= 0);
        const PlacedItem &it = map.items[(size_t)made];

        CHECK(it.name == "Shrine in Testland");
        CHECK(it.x == fx);
        CHECK(it.y == fy);
        CHECK(shrine_bit(it.table) == 21);
        CHECK(map.item_templates.size() == templates + 1);
        CHECK(shrine_bit(map.item_templates.back().table) == 21);
        CHECK(table_int(it.table, "temp") == map.item_templates.back().number);
        CHECK(shrines(map).size() == 21);
        for (const ShrineInfo &s : shrines(map)) {
            CHECK(s.problem == ShrineProblem::None);
        }
        const ShrineStamp stamp = shrine_stamp((Facing)f);
        int doors = 0, candles = 0;

        for (const ShrineTile &t : stamp.tiles) {
            const Tile &tile = map.at(fx + t.dx, fy + t.dy);

            CHECK(tile.fsprite == t.fsprite);
            CHECK((tile.flags & 4) != 0); /* indoors */
            CHECK(((tile.flags & 3) == 3) == (t.fsprite == SHRINE_WALL));
            if (t.sprite) {
                CHECK(tile.sprite == t.sprite);
            }
        }
        for (const ShrineItem &i : stamp.items) {
            const int at = map.item_at(fx + i.dx, fy + i.dy);

            REQUIRE(at >= 0);
            const int driver_nr = (int)table_int(map.items[(size_t)at].table, "driver");

            doors += driver_nr == driver::SEYANDOOR;
            candles += map.items[(size_t)at].name == "Black Candle";
        }
        CHECK(doors == 1);
        CHECK(candles == 2);
        CHECK(ed.undo());
        CHECK(map.tiles.size() == before.size());
        bool same = true;

        for (size_t i = 0; i < before.size(); i++) {
            same = same && before[i].sprite == map.tiles[i].sprite && before[i].fsprite == map.tiles[i].fsprite &&
                   before[i].flags == map.tiles[i].flags;
        }
        CHECK(same);
        CHECK(shrines(map).size() == 20);
        CHECK(map.item_at(fx, fy) < 0);
        CHECK(ed.redo());
        CHECK(shrines(map).size() == 21);
        CHECK(ed.undo());
    }
}

TEST_CASE("a shrine is refused where something stands in the room or the room leaves the map")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const std::vector<ShrineInfo> all = shrines(map);
    const PlacedItem &old = map.items[(size_t)all[0].item];
    const size_t items = map.items.size(), templates = map.item_templates.size();

    CHECK(ed.add_shrine(Facing::North, old.x, old.y, "x", err) < 0); /* on top of a shrine */
    CHECK(err.find("item") != std::string::npos);
    CHECK(ed.add_shrine(Facing::North, 1, 1, "x", err) < 0); /* off the map */
    CHECK(err.find("map") != std::string::npos);
    int fx = 0, fy = 0;

    REQUIRE(free_room(map, Facing::South, fx, fy));
    CHECK(ed.add_shrine(Facing::South, fx, fy, "", err) < 0); /* no name */
    CHECK(map.items.size() == items);
    CHECK(map.item_templates.size() == templates);
    CHECK_FALSE(ed.undo()); /* nothing was recorded */
    /* an NPC in the way */
    for (size_t i = 0; i < map.npcs.size(); i++) {
        if (map.npcs[i].on_map() && map.npcs[i].x > 8 && map.npcs[i].y > 8) {
            const int nx = map.npcs[i].x, ny = map.npcs[i].y;

            CHECK(ed.add_shrine(Facing::East, nx, ny, "x", err) < 0);
            break;
        }
    }
}

TEST_CASE("a shrine that shares a bit is flagged and can be given a free one, as one undo step")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    const int copy = ed.duplicate_item(shrines(map)[3].item, err);

    REQUIRE(copy >= 0);
    int shared = 0;

    for (const ShrineInfo &s : shrines(map)) {
        shared += s.problem == ShrineProblem::SharedBit;
    }
    CHECK(shared == 2);
    CHECK(ed.give_free_bit(copy, err));
    for (const ShrineInfo &s : shrines(map)) {
        CHECK(s.problem == ShrineProblem::None);
        if (s.item == copy) {
            CHECK(s.bit == 21);
        }
    }
    CHECK(ed.undo());
    shared = 0;
    for (const ShrineInfo &s : shrines(map)) {
        shared += s.problem == ShrineProblem::SharedBit;
    }
    CHECK(shared == 2);
    CHECK_FALSE(ed.give_free_bit(map.item_at(1, 1) >= 0 ? map.item_at(1, 1) : -1, err));
}

TEST_CASE("poles and shrines have workspaces of their own, and each takes only its own items")
{
    CHECK(workspace_info(Workspace::Poles).family == ItemFamily::Pole);
    CHECK(workspace_info(Workspace::Shrines).family == ItemFamily::Shrine);
    CHECK(workspace_edits_items(Workspace::Poles));
    CHECK(workspace_edits_items(Workspace::Shrines));
    TomlTable pole, shrine, plain;

    table_set(pole, "driver", int_value(driver::EXPLORERPOINT));
    table_set(shrine, "driver", int_value(driver::SEYANSHRINE));
    CHECK(workspace_takes_item(Workspace::Poles, pole));
    CHECK_FALSE(workspace_takes_item(Workspace::Poles, shrine));
    CHECK(workspace_takes_item(Workspace::Shrines, shrine));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, pole));
    CHECK_FALSE(workspace_takes_item(Workspace::Items, shrine));
    CHECK(workspace_takes_item(Workspace::Items, plain));
    Workspace w;

    CHECK(workspace_named("poles", w));
    CHECK(w == Workspace::Poles);
    CHECK(workspace_named("shr", w));
    CHECK(w == Workspace::Shrines);
}

TEST_CASE("a shrine's room is rebuilt to the standard one: the shrine and its bit stay, the old door and candles are "
          "replaced")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    Editor ed(map);
    int shrine = -1;

    for (const ShrineInfo &s : shrines(map)) {
        if (s.bit == 19) { /* Riddle Gorge */
            shrine = s.item;
        }
    }
    REQUIRE(shrine >= 0);
    const int x = map.items[(size_t)shrine].x, y = map.items[(size_t)shrine].y;
    const int number = map.items[(size_t)shrine].number;
    const std::vector<Tile> before = map.tiles;

    REQUIRE(ed.rebuild_shrine_room(shrine, Facing::North, err));
    CHECK(map.items[(size_t)shrine].x == x);
    CHECK(map.items[(size_t)shrine].y == y);
    CHECK(map.items[(size_t)shrine].number == number);
    CHECK(shrine_bit(map.items[(size_t)shrine].table) == 19);
    int doors = 0, candles = 0;

    for (const ShrineItem &i : shrine_stamp(Facing::North).items) {
        const int at = map.item_at(x + i.dx, y + i.dy);

        REQUIRE(at >= 0);
        doors += table_int(map.items[(size_t)at].table, "driver") == driver::SEYANDOOR;
        candles += map.items[(size_t)at].name == "Black Candle";
    }
    CHECK(doors == 1);
    CHECK(candles == 2);
    CHECK(map.at(x, y - 4).fsprite == 0);
    CHECK(map.at(x - 1, y - 4).fsprite == SHRINE_WALL);
    CHECK(shrines(map).size() == 20);
    CHECK(ed.undo());
    bool same = true;

    for (size_t i = 0; i < before.size(); i++) {
        same = same && before[i].fsprite == map.tiles[i].fsprite && before[i].flags == map.tiles[i].flags;
    }
    CHECK(same);
    /* something else in the way refuses it, changing nothing */
    int other = ed.add_item(0, x + 1, y - 2, err);

    if (other >= 0) {
        CHECK_FALSE(ed.rebuild_shrine_room(shrine, Facing::North, err));
    }
}

TEST_CASE("lists go by number, or by name and then number; the case of a name does not matter")
{
    std::vector<Npc> all(5);
    const char *names[] = {"zed", "Bob", "bob", "Amy", "bob"};
    const int numbers[] = {10, 7, 3, 99, 5};

    for (size_t i = 0; i < all.size(); i++) {
        all[i].name = names[i];
        all[i].number = numbers[i];
    }
    std::vector<int> rows = {0, 1, 2, 3, 4};

    sort_rows_by_number(all, rows);
    CHECK(rows == std::vector<int>{2, 4, 1, 0, 3}); /* 3, 5, 7, 10, 99 */
    rows = {0, 1, 2, 3, 4};
    sort_rows_by_name(all, rows);
    CHECK(rows == std::vector<int>{3, 2, 4, 1, 0}); /* Amy, bob 3, bob 5, Bob 7, zed */
    rows = {};
    sort_rows_by_name(all, rows);
    CHECK(rows.empty());
}

TEST_CASE("Studio's settings: defaults without a file, the saved widths back, a bad file or value made safe")
{
    Scratch d("studio-settings-test");
    const std::string file = (d.dir / "settings.toml").string();

    CHECK(load_settings(file) == StudioSettings{});
    CHECK(load_settings("") == StudioSettings{});

    StudioSettings s;

    s.left_panel = 400;
    s.right_panel = 512;
    REQUIRE(save_settings(file, s));
    CHECK(load_settings(file) == s);
    CHECK_FALSE(fs::exists(file + ".tmp"));
    CHECK_FALSE(save_settings("", s));
    CHECK_FALSE(save_settings((d.dir / "nowhere" / "settings.toml").string(), s));

    d.write("settings.toml", "left_panel = 5\nright_panel = 999999\n"); /* too small, too big */
    s = load_settings(file);
    CHECK(s.left_panel == MIN_LEFT_PANEL);
    CHECK(s.right_panel == MAX_PANEL);
    d.write("settings.toml", "left_panel = \"wide\"\nright_panel = 300\n"); /* one that is no number */
    s = load_settings(file);
    CHECK(s.left_panel == DEFAULT_LEFT_PANEL);
    CHECK(s.right_panel == 300);
    d.write("settings.toml", "this is = = not toml [\n");
    CHECK(load_settings(file) == StudioSettings{});
}

TEST_CASE("every field a form shows has a readable label and an explanation")
{
    for (const RecordField &f : character_record) {
        const FieldGroup g = field_group(RecordKind::Character, f.column);
        const bool content = g != FieldGroup::Runtime && g != FieldGroup::Player && g != FieldGroup::State;

        INFO("character field ", f.column);
        if (content) {
            const FieldHelp *h = field_help(RecordKind::Character, f.column);

            REQUIRE(h != nullptr);
            CHECK(std::string(h->label).size() > 2);
            CHECK(std::string(h->help).size() > 10);
            CHECK(field_title(RecordKind::Character, f.column) == h->label);
        }
        CHECK(field_tooltip(RecordKind::Character, f.column).find(f.column) != std::string::npos);
    }
    for (const RecordField &f : item_record) {
        INFO("item field ", f.column);
        const FieldHelp *h = field_help(RecordKind::Item, f.column);

        REQUIRE(h != nullptr);
        CHECK(std::string(h->label).size() > 2);
        CHECK(std::string(h->help).size() > 10);
    }
    /* every heading field_columns can give has an explanation */
    for (const char *key : {"attrib", "skill", "hp", "endurance", "mana"}) {
        for (const std::string &h : field_columns(RecordKind::Item, key, 3)) {
            CHECK(column_help(RecordKind::Item, h) != nullptr);
        }
        for (const std::string &h : field_columns(RecordKind::Character, key, 5)) {
            CHECK(column_help(RecordKind::Character, h) != nullptr);
        }
    }
    for (const std::string &h : field_columns(RecordKind::Item, "armor", 2)) {
        CHECK(column_help(RecordKind::Item, h) != nullptr);
    }
    /* what has no entry still gets a readable title, without the engine's prefix */
    CHECK(field_title(RecordKind::Character, "state_talked_to") == "Talked to");
    CHECK(field_title(RecordKind::Item, "something_new") == "Something new");
}

TEST_CASE("every character and item field is in a group of its own kind's form, none falls into Other")
{
    for (const RecordField &f : character_record) {
        INFO("character field ", f.column);
        const FieldGroup g = field_group(RecordKind::Character, f.column);
        const auto &order = group_order(RecordKind::Character);

        CHECK(g != FieldGroup::Other);
        CHECK(std::find(order.begin(), order.end(), g) != order.end());
    }
    for (const RecordField &f : item_record) {
        INFO("item field ", f.column);
        const FieldGroup g = field_group(RecordKind::Item, f.column);
        const auto &order = group_order(RecordKind::Item);

        CHECK(g != FieldGroup::Other);
        CHECK(std::find(order.begin(), order.end(), g) != order.end());
    }
    CHECK(field_group(RecordKind::Item, "something_new") == FieldGroup::Other); /* an unknown field is not lost */
    CHECK(field_group(RecordKind::Character, "npc_say_something") == FieldGroup::Speech);
    CHECK(field_group(RecordKind::Character, "state_talked_to") == FieldGroup::State);
    CHECK(std::string(group_title(FieldGroup::Identity)) == "Identity");
    /* each form lists every group once, Other last */
    for (RecordKind k : {RecordKind::Item, RecordKind::Character}) {
        const auto &order = group_order(k);
        std::set<FieldGroup> seen(order.begin(), order.end());

        CHECK(seen.size() == order.size());
        CHECK(order.back() == FieldGroup::Other);
    }
}

TEST_CASE("fields that hold template numbers or skills say what they point to")
{
    CHECK(field_ref(RecordKind::Character, "item") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "worn") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_sale") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_protect_template") == RefKind::CharTemplate);
    CHECK(field_ref(RecordKind::Character, "npc_teach_skill") == RefKind::Skill);
    CHECK(field_ref(RecordKind::Item, "temp") == RefKind::ItemTemplate);
    CHECK(field_ref(RecordKind::Item, "data") == RefKind::None);
    CHECK(field_ref(RecordKind::Character, "hp") == RefKind::None);

    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, err));
    /* Geoffrey's worn list and what he sells are item templates */
    const Npc *geoffrey = nullptr;

    for (const Npc &n : map.npcs) {
        if (n.number == 5) {
            geoffrey = &n;
        }
    }
    REQUIRE(geoffrey);
    const TomlValue *worn = toml_find(geoffrey->table, "worn");

    REQUIRE(worn);
    int named = 0;

    for (const TomlValue &e : worn->array) {
        if (e.integer > 0) {
            CHECK_FALSE(ref_name(map, RefKind::ItemTemplate, (int)e.integer).empty());
            named++;
        }
    }
    CHECK(named > 0);
    CHECK(ref_name(map, RefKind::ItemTemplate, 0).empty());
    CHECK(ref_name(map, RefKind::ItemTemplate, 99999999).empty());
    CHECK(ref_name(map, RefKind::CharTemplate, 5) == "Geoffrey");
    CHECK(ref_name(map, RefKind::Skill, 0) == "Hand to Hand");
    CHECK(ref_name(map, RefKind::Skill, -1).empty());
    CHECK(ref_name(map, RefKind::Skill, MAXSKILL).empty());
}

TEST_CASE("toml: arrays nested past the limit are refused, not followed until the stack ends")
{
    TomlTable t;
    std::string err;

    CHECK(toml_parse("x = " + std::string(32, '[') + std::string(32, ']') + "\ny = [[1], [2]]", t, err));
    CHECK_FALSE(toml_parse("x = " + std::string(33, '[') + std::string(33, ']'), t, err));
    CHECK(err.find("nested") != std::string::npos);
    CHECK_FALSE(toml_parse("x = " + std::string(1000000, '['), t, err));
}

TEST_CASE("graphics pack: a picture whose header claims a huge size is refused, not allocated")
{
    Scratch s("studio_pack_huge_test");
    std::string err;
    LegacyPack lp;
    unsigned char bmp[54] = {'B', 'M', 54, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0};
    const int wide = 26884, high = -65536;

    memcpy(bmp + 18, &wide, 4);
    memcpy(bmp + 22, &high, 4);
    bmp[26] = 1, bmp[28] = 24;
    std::ofstream(s.dir / "00001.bmp", std::ios::binary).write((const char *)bmp, sizeof(bmp));
    std::ofstream(s.dir / "00002.png", std::ios::binary) << "no png at all";
    REQUIRE(lp.open(s.dir.string(), err));
    REQUIRE(lp.entries().size() == 2);
    CHECK(lp.entries()[0].w == 26884);
    CHECK(lp.entries()[0].h == 65536);
    for (const PackEntry &e : lp.entries()) {
        CHECK(lp.load(e, err) == nullptr);
        CHECK(err.find("pixels a side") != std::string::npos);
    }
}

TEST_CASE("workspaces: the rail has each once, NPCs under Items")
{
    std::set<int> seen;

    for (int i = 0; i < WORKSPACES; i++) {
        seen.insert((int)workspace_at(i));
    }
    CHECK(seen.size() == (size_t)WORKSPACES);
    CHECK(workspace_at((int)Workspace::Items + 1) == Workspace::Npcs);
}
