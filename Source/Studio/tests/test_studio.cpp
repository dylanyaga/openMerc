#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include "edit/editor.h"
#include "gfx/sprite_files.h"
#include "view/overview.h"
#include "view/projection.h"
#include "world/chunk_writer.h"
#include "world/map_data.h"
#include "world/map_flags.h"

namespace fs = std::filesystem;

namespace {

const std::string REPO = std::string(STUDIO_SOURCE_DIR) + "/..";
const std::string CONTENT = REPO + "/Server/content";
const std::string GFX = REPO + "/../Resources/Graphics/Converted";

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
    CHECK(map.zones.size() >= 2);
    CHECK(map.zones.at(1) == "Strange Forest");
    CHECK(map.at(15 * 32 + 5, 7 * 32 + 5).zone != 65535); /* the zone layer is read without damage */
}

TEST_CASE("a chunk with a short row is refused with its file name and the row")
{
    Scratch s("studio-test-short-row");

    s.write("map/00-00.toml", layer("sprite", 7, 32, 31));
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), err));
    CHECK(err.find("00-00.toml") != std::string::npos);
    CHECK(err.find("row 0") != std::string::npos);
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

TEST_CASE("a chunk's layers land on the right tiles and a missing layer stays empty")
{
    Scratch s("studio-test-layers");

    s.write("map/02-01.toml", layer("sprite", 11) + layer("flags", 5));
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

    ed.brush.layer = Layer::Object;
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
    ed.brush.layer = Layer::Object;
    ed.pick(5, 5);
    CHECK(ed.brush.sprite == 41);
    ed.brush.layer = Layer::Zone;
    ed.pick(5, 5);
    CHECK(ed.brush.zone == 2);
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
    ed.brush.flag_bit = 12;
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
    CHECK((again.at(5, 4).flags >> 12 & 1) == 1);
    CHECK((again.at(6, 4).flags >> 12 & 1) == (map.at(6, 4).flags >> 12 & 1));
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
    std::vector<SpriteUse> floors, objects;

    sprite_usage(map, floors, objects);
    REQUIRE(floors.size() == 2);
    CHECK(floors[0].sprite == 7);
    CHECK(floors[0].count == 2);
    CHECK(floors[1].sprite == 3);
    REQUIRE(objects.size() == 1);
    CHECK(objects[0].sprite == 9);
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
