#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include "gfx/sprite_files.h"
#include "view/overview.h"
#include "view/projection.h"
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
