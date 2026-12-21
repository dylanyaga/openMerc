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
 * The content files (content.h) and their TOML subset (toml.h): dump then
 * load changes nothing; edits to the files arrive in the world; bad files
 * are refused before anything changes.
 */
#include "testutil.h"

#include <cstring>
#include <fstream>
#include <vector>

#include "storage/db/db.h"
#include "Common/toml.h"
#include "storage/content.h"
#include "app/content_commands.h"
#include "core/server.h"
#include "storage/storage.h"
#include "core/world.h"
#include "game/world/area.h"
#include "app/app.h"
#include "game/items/item_data.h"
#include "game/items/item_pool.h"

TEST_CASE("toml: the subset we write and read")
{
    TomlTable t;
    std::string err;

    REQUIRE(toml_parse("# a comment\n"
                       "a = 12   # trailing comment\n"
                       "b = -3\n"
                       "s = \"x\\\"y\\\\z\\u0000\\u00E9\\n\"\n"
                       "arr = [\n  [1, 2],\n  [3, 4],\n]\n"
                       "empty = []\n",
                       t, err));
    REQUIRE(t.size() == 5);
    CHECK(toml_find(t, "a")->integer == 12);
    CHECK(toml_find(t, "b")->integer == -3);
    CHECK(toml_find(t, "s")->string == std::string("x\"y\\z\0\xe9\n", 8)); /* \u00XX = one byte */
    const TomlValue *arr = toml_find(t, "arr");
    REQUIRE(arr->array.size() == 2);
    CHECK(arr->array[1].array[0].integer == 3);
    CHECK(toml_find(t, "empty")->array.empty());
    CHECK(toml_find(t, "nothing") == nullptr);

    const unsigned char bytes[] = {'a', '"', 0, 0x7f, 0xff, '\\'};
    std::string q = toml_quote(bytes, sizeof(bytes));
    CHECK(q == "\"a\\\"\\u0000\\u007F\\u00FF\\\\\"");
    REQUIRE(toml_parse("k = " + q + "\n", t, err));
    CHECK(toml_find(t, "k")->string == std::string((const char *)bytes, sizeof(bytes)));

    CHECK_FALSE(toml_parse("a = 1\nb = \"open\n", t, err));
    CHECK(err.find("line 2") == 0);
    CHECK_FALSE(toml_parse("a = 1\na = 2\n", t, err));
    CHECK(err.find("set twice") != std::string::npos);
    CHECK_FALSE(toml_parse("a = [1, 2\n", t, err));
    CHECK_FALSE(toml_parse("a = 1 2\n", t, err));
    CHECK_FALSE(toml_parse("= 1\n", t, err));
}

namespace {

const char *const FILES[] = {"char.dat", "item.dat", "effect.dat", "tchar.dat", "titem.dat", "global.dat", "map.dat"};

/* the world in world.db, as its seven arrays (World::write_image) */
std::vector<std::string> dat_files(const fs::path &dir)
{
    std::vector<std::string> out;

    REQUIRE(storage().open());
    REQUIRE(world.write_image((dir / "image").c_str()));
    storage().close();
    for (const char *f : FILES) {
        out.push_back(read_file(dir / "image" / f));
    }
    return out;
}

/* the one file in <dir> whose name starts with <prefix> */
fs::path file_for(const fs::path &dir, const std::string &prefix)
{
    for (const auto &e : fs::directory_iterator(dir)) {
        if (e.path().filename().string().rfind(prefix, 0) == 0) {
            return e.path();
        }
    }
    return fs::path();
}

int dump(void)
{
    int rc = 0;

    capture_stdout([&] { rc = cmd_dump_content(nullptr); });
    return rc;
}

int load(std::string *err = nullptr)
{
    int rc = 0;
    std::string e = capture_stderr([&] { capture_stdout([&] { rc = cmd_load_content(nullptr); }); });

    if (err) {
        *err = e;
    }
    return rc;
}

/* with the world open (as the server has it) */
template <typename F> void with_world(F f)
{
    REQUIRE(storage().open());
    f();
    storage().close();
}

} // namespace

/* the tests that read the shipped content: the content shake (tests/content_shake.py) leaves them out */
TEST_SUITE_BEGIN("content");

TEST_CASE("content: dump then load changes nothing, byte for byte")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    auto before = dat_files(d.path);
    REQUIRE(dump() == 0);
    CHECK(fs::exists("content/char_templates"));
    CHECK(fs::exists(file_for("content/char_templates", "0364-grolm")));
    CHECK(fs::exists("content/map/00-00.toml"));
    REQUIRE(load() == 0);
    auto after = dat_files(d.path);
    for (size_t i = 0; i < before.size(); i++) {
        INFO(FILES[i]);
        CHECK(before[i] == after[i]);
    }
}

TEST_CASE("content: loading again keeps a spawner's guards")
{
    /* the data slots in which a spawner holds the characters it made: they are the world's state, so a load
       must not take them from the files (the guards would live on and the spawner would make new ones) */
    const struct {
        int driver, first, last;
    } spawners[] = {{IDR_GREENBALL, 1, 3}, {IDR_SPIDERWEB, 1, 3}, {IDR_PENTAGRAM, 1, 3}, {IDR_GRAVE, 0, 0}};
    TempDir d;
    Cwd cwd(d.path);
    int found[4] = {0, 0, 0, 0};

    copy_world(d.path);
    REQUIRE(dump() == 0);
    with_world([&] {
        for (int k = 0; k < 4; k++) {
            for (Item it : Item::all()) {
                if (it->used == USE_ACTIVE && it->driver == spawners[k].driver && !it->carried && (it->x || it->y)) {
                    found[k] = it.nr();
                    break;
                }
            }
            INFO("driver ", spawners[k].driver);
            REQUIRE(found[k] != 0);
            for (int g = spawners[k].first; g <= spawners[k].last; g++) {
                Item(found[k])->data[g] = (unsigned)(100 + g);
            }
        }
    });
    REQUIRE(load() == 0);
    with_world([&] {
        for (int k = 0; k < 4; k++) {
            INFO("driver ", spawners[k].driver);
            for (int g = spawners[k].first; g <= spawners[k].last; g++) {
                CHECK(Item(found[k])->data[g] == (unsigned)(100 + g));
            }
        }
    });
}

TEST_CASE("content: tombstones are the world's, not content")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    /* three tombstones made after the dump: one on open ground, one that has taken a content item's number, one
       that lies where a content item belongs */
    int plain = 0, number = 0, tile = 0, in_number = 0, in_tile = 0;
    unsigned int number_at = 0, tile_at = 0;
    with_world([&] {
        game().item_pool.init();
        auto placed = [](Item it) {
            return it->used == USE_ACTIVE && !it->carried && (it->x || it->y) && it->driver == 0;
        };
        for (Item it : Item::all()) {
            if (placed(it)) {
                if (!in_number) {
                    in_number = it.nr();
                } else {
                    in_tile = it.nr();
                    break;
                }
            }
        }
        REQUIRE(in_tile != 0);
        auto tomb = [](unsigned int body) {
            Item t = Item::create(IT_TOMBSTONE);
            REQUIRE(t);
            REQUIRE(t->driver == IDR_TOMB);
            TombData(t).set_body(body);
            return t;
        };
        Item a = tomb(1001);
        REQUIRE(a.drop_near(512, 512));
        plain = a.nr();

        /* the content item of this number is gone and a tombstone got the number */
        const int nx = Item(in_number)->x, ny = Item(in_number)->y;
        Tile(XY2M(nx, ny))->it = 0;
        Item(in_number)->used = USE_EMPTY;
        Item b = tomb(1002);
        REQUIRE(b.drop_near(600, 600));
        Item(in_number).rec() = b.rec();
        Tile(XY2M(b->x, b->y))->it = (unsigned)in_number;
        number_at = (unsigned)XY2M(b->x, b->y);
        b->used = USE_EMPTY;
        number = in_number;

        /* a tombstone lies where the content item was */
        const int tx = Item(in_tile)->x, ty = Item(in_tile)->y;
        Tile(XY2M(tx, ty))->it = 0;
        Item(in_tile)->used = USE_EMPTY;
        Item c = tomb(1003);
        REQUIRE(c.drop_at(tx, ty));
        tile = c.nr();
        tile_at = (unsigned)XY2M(tx, ty);
        REQUIRE(tile != number);
    });
    REQUIRE(load() == 0);
    with_world([&] {
        /* every body's tombstone is still there, on the map */
        int found[3] = {0, 0, 0};
        for (Item it : Item::all()) {
            if (it->used != USE_EMPTY && it->driver == IDR_TOMB) {
                const unsigned int body = TombData(it).body();
                if (body >= 1001 && body <= 1003) {
                    found[body - 1001] = it.nr();
                    CHECK(Tile(XY2M(it->x, it->y))->it == (unsigned)it.nr());
                }
            }
        }
        CHECK(found[0] == plain);
        CHECK(found[1] != 0);
        CHECK(found[1] != number); /* it gave the number back */
        CHECK(found[2] == tile);
        /* and the content items are back in their places */
        CHECK(Item(in_number)->driver == 0);
        CHECK(Item(in_number)->used != USE_EMPTY);
        CHECK(Tile(tile_at)->it == (unsigned)in_tile);
        CHECK(Tile(number_at)->it == (unsigned)found[1]);
    });
    /* a dump writes none of them */
    REQUIRE(dump() == 0);
    int tombs = 0;
    for (const auto &e : fs::directory_iterator("content/items")) {
        std::ifstream in(e.path());
        std::string line;
        while (std::getline(in, line)) {
            tombs += line == "driver              = 7";
        }
    }
    CHECK(tombs == 0);
    /* and a file that holds one is refused */
    std::ofstream("content/items/009999-grave.toml") << "used = 1\ndriver = 7\nx = 700\ny = 700\n";
    std::string err;
    CHECK(load(&err) != 0);
    CHECK(err.find("tombstone is not content") != std::string::npos);
}

TEST_CASE("content: what lies in a no-despawn place is the world's")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    int templ = 0, kept = 0, gone = 0, spot = 0, open = 0;
    with_world([&] {
        game().item_pool.init();
        for (int n = 1; n < MAXTITEM && !templ; n++) {
            const struct item &t = world.item_templates[n];
            if (t.used != USE_EMPTY && (t.flags & IF_TAKE) && t.driver == 0) {
                templ = n;
            }
        }
        REQUIRE(templ != 0);
        auto drop = [&](bool no_despawn) {
            for (int y = 400; y < 600; y++) {
                for (int x = 400; x < 600; x++) {
                    if (((Tile::at(x, y)->flags & MF_NOEXPIRE) != 0) != no_despawn) {
                        continue;
                    }
                    Item it = Item::create(templ);
                    if (it.drop_at(x, y)) {
                        return it.nr();
                    }
                    it->used = USE_EMPTY;
                }
            }
            return 0;
        };
        kept = drop(true);
        gone = drop(false);
        REQUIRE(kept != 0);
        REQUIRE(gone != 0);
        spot = XY2M(Item(kept)->x, Item(kept)->y);
        open = XY2M(Item(gone)->x, Item(gone)->y);
    });
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(Item(kept)->used != USE_EMPTY);
        CHECK(Tile(spot)->it == (unsigned)kept);
        /* on ordinary ground the files still are all there is */
        CHECK(Item(gone)->used == USE_EMPTY);
        CHECK(Tile(open)->it == 0);
    });
    /* a dump does not write it, and a file that holds one is refused */
    REQUIRE(dump() == 0);
    const std::string at = "\nx                   = " + std::to_string(spot % MAPX) +
                           "\ny                   = " + std::to_string(spot / MAPX) + "\n";
    int written = 0;
    for (const auto &e : fs::directory_iterator("content/items")) {
        std::ifstream in(e.path());
        const std::string text(std::istreambuf_iterator<char>(in), {});
        written += text.find(at) != std::string::npos;
    }
    CHECK(written == 0);
    std::ofstream("content/items/009999-loot.toml") << "used = 1\nflags = " << (unsigned long long)IF_TAKE
                                                    << "\nx = " << spot % MAPX << "\ny = " << spot / MAPX << "\n";
    std::string err;
    CHECK(load(&err) != 0);
    CHECK(err.find("no-despawn") != std::string::npos);
}

TEST_CASE("content: a carried item in a content file's number moves out of the way")
{
    TempDir d;
    Cwd cwd(d.path);
    int slot = 0, holder = 0, moved = 0;

    copy_world(d.path);
    REQUIRE(dump() == 0);
    with_world([&] {
        for (Item it : Item::all()) {
            if (it->used == USE_ACTIVE && !it->carried && (it->x || it->y)) {
                slot = it.nr();
                break;
            }
        }
        REQUIRE(slot != 0);
        /* the placed item is gone from the map and a character's item has its number */
        Tile(XY2M(Item(slot)->x, Item(slot)->y))->it = 0;
        for (Character c : Character::all()) {
            if (c.is_player()) {
                holder = c.nr();
                break;
            }
        }
        REQUIRE(holder != 0);
        Item(slot)->carried = (unsigned short)holder;
        Item(slot)->x = Item(slot)->y = 0;
        Character(holder)->item[MAXINV - 1] = (unsigned)slot;
    });
    REQUIRE(load() == 0);
    with_world([&] {
        moved = (int)Character(holder)->item[MAXINV - 1];
        CHECK(moved != slot);
        CHECK(Item(moved)->carried == holder);
        CHECK(Item(slot)->carried == 0);
        CHECK(Item(slot)->used != USE_EMPTY);
        bool on_map = Item(slot)->x || Item(slot)->y;
        CHECK(on_map);
    });
}

TEST_CASE("content: edits arrive; bad files are refused before anything changes")
{
    TempDir d;
    Cwd cwd(d.path);
    std::string err;

    copy_world(d.path);
    REQUIRE(dump() == 0);

    /* a template renamed, another deleted */
    fs::path grolm = file_for("content/char_templates", "0364-");
    std::string text = read_file(grolm);
    size_t at = text.find("name                = \"Grolm\"");
    REQUIRE(at != std::string::npos);
    text.replace(at, strlen("name                = \"Grolm\""), "name                = \"Big Grolm\"");
    write_file(grolm, text);
    fs::path gone = file_for("content/char_templates", "0002-");
    fs::remove(gone);

    /* a placed item moved, one removed, a new one added on an empty tile */
    fs::path door = file_for("content/items", "000008-");
    text = read_file(door);
    at = text.find("x                   = 449");
    REQUIRE(at != std::string::npos);
    text.replace(at, strlen("x                   = 449"), "x                   = 450");
    write_file(door, text);
    fs::path removed = file_for("content/items", "000003-");
    fs::remove(removed);
    int newnr = 0;
    with_world([&] {
        for (int n = MAXITEM - 1; n > 0 && !newnr; n--) {
            if (world.items[n].used == USE_EMPTY) {
                newnr = n;
            }
        }
        CHECK(v(world.map[449 + 369 * MAPX].it) == 8u);
        CHECK(v(world.map[450 + 369 * MAPX].it) == 0u);
        CHECK(v(world.map[10 + 10 * MAPX].it) == 0u);
    });
    char name[64];
    snprintf(name, sizeof(name), "content/items/%06d-sign.toml", newnr);
    write_file(name, "used = 1\nname = \"Sign\"\nx = 10\ny = 10\n");

    /* first a bad file: an unknown key; nothing may change */
    auto before = dat_files(d.path);
    write_file("content/item_templates/0001-blank-template.toml", "used = 1\nnmae = \"typo\"\n");
    CHECK(load(&err) == 1);
    CHECK(err.find("unknown key nmae") != std::string::npos);
    CHECK(dat_files(d.path) == before);
    fs::remove("content/item_templates/0001-blank-template.toml");

    REQUIRE(load(&err) == 0);
    with_world([&] {
        CHECK(std::string(world.char_templates[364].name) == "Big Grolm");
        CHECK(world.char_templates[2].used == USE_EMPTY);
        CHECK(v(world.item_templates[1].used) == USE_EMPTY); /* its file was removed too */
        CHECK(v(world.items[8].x) == 450);
        CHECK(v(world.map[449 + 369 * MAPX].it) == 0u);
        CHECK(v(world.map[450 + 369 * MAPX].it) == 8u);
        CHECK(world.items[3].used == USE_EMPTY);
        CHECK(std::string(world.items[newnr].name) == "Sign");
        CHECK(v(world.map[10 + 10 * MAPX].it) == (unsigned int)newnr);
    });
}

TEST_CASE("content: an edit lands in world.db")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    fs::path grolm = file_for("content/char_templates", "0364-");
    std::string text = read_file(grolm);
    size_t at = text.find("alignment           = -1250");
    REQUIRE(at != std::string::npos);
    text.replace(at, strlen("alignment           = -1250"), "alignment           = -1300");
    write_file(grolm, text);
    REQUIRE(load() == 0);

    Db db;
    REQUIRE(db.open("world.db", false));
    Stmt st(db, "SELECT alignment FROM char_templates WHERE id=364");
    REQUIRE(st.step());
    CHECK(st.integer(0) == -1300);
}

TEST_CASE("content: the zone layer paints tiles; a chunk without one has none; an edit arrives")
{
    TempDir d;
    Cwd cwd(d.path);
    auto zone = [](int x, int y) {
        return (int)game().world.map[(size_t)x + (size_t)y * MAPX].zone;
    };

    copy_world(d.path);
    REQUIRE(dump() == 0);
    REQUIRE(storage().open());
    /* a chunk's file has a zone layer exactly where some tile of it has a zone; any painted tile will do */
    int px = -1, py = -1, painted = 0;
    for (int y = 0; y < MAPY && px < 0; y++) {
        for (int x = 0; x < MAPX && px < 0; x++) {
            if (zone(x, y)) {
                px = x;
                py = y;
                painted = zone(x, y);
            }
        }
    }
    REQUIRE(px >= 0);
    char name[64];
    snprintf(name, sizeof(name), "content/map/%02d-%02d.toml", px / 32, py / 32);
    const fs::path file = name;
    int with_layer = 0, without_layer = 0, wrong = 0;
    for (const auto &entry : fs::directory_iterator("content/map")) {
        if (entry.path().extension() != ".toml") {
            continue;
        }
        const std::string text = read_file(entry.path());
        const bool has = text.find("zone = [") != std::string::npos;
        int cx = 0, cy = 0;
        REQUIRE(sscanf(entry.path().filename().c_str(), "%d-%d", &cx, &cy) == 2);
        bool any = false;
        for (int y = cy * 32; y < cy * 32 + 32; y++) {
            for (int x = cx * 32; x < cx * 32 + 32; x++) {
                any = any || zone(x, y) != 0;
            }
        }
        (has ? with_layer : without_layer)++;
        wrong += has != any;
    }
    CHECK(with_layer > 0);
    CHECK(without_layer > 0);
    CHECK(wrong == 0);
    storage().close();

    /* moving the zone to another number in one chunk lands in the world; a file without
       the layer clears it again */
    const int other = painted == 7 ? 8 : 7;
    std::string text = read_file(file);
    size_t at = text.find("zone = [");
    REQUIRE(at != std::string::npos);
    std::string edited = text.substr(0, at);
    for (size_t i = at; i < text.size();) { /* each whole number of the layer that is the painted zone */
        if (isdigit((unsigned char)text[i])) {
            size_t j = i;

            while (j < text.size() && isdigit((unsigned char)text[j])) {
                j++;
            }
            edited += atoi(text.substr(i, j - i).c_str()) == painted ? std::to_string(other) : text.substr(i, j - i);
            i = j;
        } else {
            edited += text[i++];
        }
    }
    write_file(file, edited);
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(zone(px, py) == other);
    storage().close();

    write_file(file, text.substr(0, at));
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(zone(px, py) == 0);
    storage().close();

    /* a zone layer of the wrong size is refused */
    write_file(file, text.substr(0, at) + "zone = [[1, 2]]\n");
    CHECK(load() != 0);
}

TEST_CASE("content: the zone files are the zones; bad ones are refused before anything changes")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    size_t files = 0;
    std::string first_file;
    for (const auto &entry : fs::directory_iterator("content/zones")) {
        files++;
        if (first_file.empty() || entry.path().string() < first_file) {
            first_file = entry.path().string();
        }
    }
    REQUIRE(files > 0);
    const int first_id = atoi(fs::path(first_file).filename().c_str());

    /* an edit, a new zone with no effects, a zone with two kinds' worth (one kind is all there is) */
    write_file(first_file, "name = \"Edited\"\neffects = [[\"fog\", 25]]\n");
    write_file("content/zones/00777-the-moor.toml", "# a comment\nname = \"The \\\"Moor\\\"\"\n");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    REQUIRE(game().zones.list.size() == files + 1);
    CHECK(game().zones.find(first_id)->name == "Edited");
    CHECK(game().zones.find(first_id)->effect(ZE_FOG)->strength == 25);
    CHECK(game().zones.find(777)->name == "The \"Moor\"");
    CHECK(game().zones.find(777)->effects.empty());
    storage().close();

    /* a zone without a file is gone */
    fs::remove("content/zones/00777-the-moor.toml");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(game().zones.list.size() == files);
    CHECK(game().zones.find(777) == nullptr);
    storage().close();

    /* bad files change nothing */
    const char *bad[] = {
            "name = \"x\"\neffects = [[\"fog\", 101]]\n",
            "name = \"x\"\neffects = [[\"fog\", -1]]\n",
            "name = \"x\"\neffects = [[\"fog\", \"thick\"]]\n",
            "name = \"x\"\neffects = [[\"lava\", 5]]\n",
            "name = \"x\"\neffects = [[\"fog\", 5], [\"fog\", 6]]\n",
            "name = \"x\"\neffects = [[\"fog\"]]\n",
            "name = \"x\"\neffects = [5]\n",
            "name = \"x\"\neffects = 5\n",
            "effects = []\n",
            "name = \"\"\n",
            "name = \"x\"\nfog = 5\n",
    };
    for (const char *text : bad) {
        INFO(text);
        write_file("content/zones/00009-bad.toml", text);
        CHECK(load() != 0);
    }
    write_file("content/zones/00000-zero.toml", "name = \"x\"\n");
    fs::remove("content/zones/00009-bad.toml");
    CHECK(load() != 0);
    write_file("content/zones/65536-high.toml", "name = \"x\"\n");
    fs::remove("content/zones/00000-zero.toml");
    CHECK(load() != 0);
    fs::remove("content/zones/65536-high.toml");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(game().zones.find(first_id)->effect(ZE_FOG)->strength == 25);
    storage().close();
}

TEST_CASE("content: areas.toml holds the areas; a bad one is refused, a missing one changes nothing")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    REQUIRE(fs::exists("content/areas.toml"));

    write_file("content/areas.toml",
               "areas = [\n  [10, 20, 30, 40, \"The Moor\", 1],\n  [0, 0, 1023, 1023, \"Everywhere\", 0],\n]\n");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    REQUIRE(game().areas.list.size() == 2);
    CHECK(game().areas.list[0].name == "The Moor");
    CHECK(game().areas.list[0].x2 == 30);
    CHECK(std::string(get_area_m(15, 25, 0)) == "The Moor, Everywhere");
    storage().close();

    /* world.db keeps them: a dump writes the same text back */
    REQUIRE(dump() == 0);
    CHECK(read_file("content/areas.toml").find("Everywhere") != std::string::npos);

    const char *bad[] = {
            "areas = [[5, 5, 4, 9, \"x\", 0]]\n",    /* corners the wrong way round */
            "areas = [[0, 0, 1024, 9, \"x\", 0]]\n", /* off the map */
            "areas = [[0, 0, 5, 9, \"\", 0]]\n",     /* no name */
            "areas = [[0, 0, 5, 9, \"x\", 4]]\n",    /* how */
            "areas = [[0, 0, 5, 9, \"x\"]]\n",       /* a value short */
            "areas = 5\n",
            "name = \"x\"\n",
    };
    for (const char *text : bad) {
        INFO(text);
        write_file("content/areas.toml", text);
        CHECK(load() != 0);
    }
    fs::remove("content/areas.toml");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(game().areas.list.size() == 2); /* no file: the areas stay as they were */
    storage().close();
}

TEST_CASE("content: a zone's weather per season loads, dumps back and refuses what is wrong")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    REQUIRE(dump() == 0);
    write_file("content/zones/00007-the-moor.toml",
               "name = \"The Moor\"\neffects = [[\"fog\", 20]]\nwinter = [\n  [4, 2, 8, [\"snow\", 30, 90], "
               "[\"clouds\", 60, 90]],\n"
               "  [2, 3, 3],\n]\nspring = [\n  [1, 1, 240, [\"rain\", 0, 100]],\n]\n");
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    const Zone *z = game().zones.find(7);
    REQUIRE(z);
    CHECK(z->climate[(size_t)Season::summer].empty());
    CHECK(z->climate[(size_t)Season::spring].size() == 1);
    REQUIRE(z->climate[(size_t)Season::winter].size() == 2);
    const WeatherSpell &w = z->climate[(size_t)Season::winter][0];
    CHECK(w.weight == 4);
    CHECK(w.hours_lo == 2);
    CHECK(w.hours_hi == 8);
    REQUIRE(w.effects.size() == 2);
    CHECK(w.effects[0].kind == ZE_CLOUDS); /* by kind */
    CHECK(w.effects[1].kind == ZE_SNOW);
    CHECK(w.effects[1].lo == 30);
    CHECK(w.effects[1].hi == 90);
    CHECK(z->climate[(size_t)Season::winter][1].effects.empty());
    storage().close();

    /* dumped and loaded again it is the same */
    REQUIRE(storage().open());
    Zones before = game().zones;
    storage().close();
    REQUIRE(dump() == 0);
    REQUIRE(load() == 0);
    REQUIRE(storage().open());
    CHECK(game().zones == before);
    storage().close();

    const char *bad[] = {
            "name = \"x\"\nwinter = 5\n",
            "name = \"x\"\nwinter = [5]\n",
            "name = \"x\"\nwinter = [[0, 1, 2]]\n",
            "name = \"x\"\nwinter = [[1, 0, 2]]\n",
            "name = \"x\"\nwinter = [[1, 5, 2]]\n",
            "name = \"x\"\nwinter = [[1, 1, 241]]\n",
            "name = \"x\"\nwinter = [[1, 1, 2, [\"lava\", 1, 2]]]\n",
            "name = \"x\"\nwinter = [[1, 1, 2, [\"snow\", 5, 2]]]\n",
            "name = \"x\"\nwinter = [[1, 1, 2, [\"snow\", 5, 101]]]\n",
            "name = \"x\"\nwinter = [[1, 1, 2, [\"snow\", 5]]]\n",
            "name = \"x\"\nwinter = [[1, 1, 2, [\"snow\", 5, 6], [\"snow\", 1, 2]]]\n",
            "name = \"x\"\nmonsoon = [[1, 1, 2]]\n",
    };
    for (const char *text : bad) {
        INFO(text);
        write_file("content/zones/00009-bad.toml", text);
        CHECK(load() != 0);
    }
}

TEST_CASE("content: the fresh world made from content/ dumps back to exactly content/")
{
    TempDir d;
    Cwd cwd(d.path);
    fs::path committed = source_dir() / "content", seed = source_dir() / ".obj" / "seed" / "world.db";

    REQUIRE(fs::is_directory(committed));
    REQUIRE(fs::exists(seed)); /* make seed (make test does) */
    fs::copy_file(seed, "world.db");
    REQUIRE(dump() == 0);

    /* the same files with the same text, both ways */
    size_t n = 0;
    for (const auto &e : fs::recursive_directory_iterator("content")) {
        if (!e.is_regular_file()) {
            continue;
        }
        fs::path rel = fs::relative(e.path(), "content");
        if (rel.string().rfind(".studio-backup", 0) == 0) {
            continue; /* Studio's copies of what it saved over are not content */
        }
        INFO(rel.string() << ": init (load-content, populate) must not change the content");
        REQUIRE(fs::exists(committed / rel));
        CHECK(read_file(e.path()) == read_file(committed / rel));
        n++;
    }
    size_t m = 0;
    for (const auto &e : fs::recursive_directory_iterator(committed)) {
        m += e.is_regular_file() && e.path().extension() == ".toml" /* not README.md */ &&
             fs::relative(e.path(), committed).string().rfind(".studio-backup", 0) != 0;
    }
    CHECK(m == n);
}

TEST_CASE("content: a moved lamp's light moves with it")
{
    TempDir d;
    Cwd cwd(d.path);
    int lamp = 0, from = 0, to = 10 + 10 * MAPX;
    int from_light = 0, to_light = 0;

    copy_world(d.path);
    with_world([&] {
        for (int n = 1; n < MAXITEM && !lamp; n++) {
            const struct item &x = world.items[n];
            if (x.used != USE_EMPTY && !x.carried && (x.x || x.y) && x.light[x.active ? 1 : 0] > 0) {
                lamp = n;
                from = x.x + x.y * MAPX;
            }
        }
        REQUIRE(lamp > 0);
        from_light = world.map[from].light;
        to_light = world.map[to].light;
        CHECK(v(world.map[to].it) == 0u);
    });
    REQUIRE(dump() == 0);

    char prefix[16];
    snprintf(prefix, sizeof(prefix), "%06d-", lamp);
    fs::path f = file_for("content/items", prefix);
    std::string text = read_file(f);
    char was[64];
    for (const char *key : {"x", "y"}) {
        int value = std::string(key) == "x" ? from % MAPX : from / MAPX;
        snprintf(was, sizeof(was), "%-19s = %d\n", key, value);
        size_t at = text.find(was);
        REQUIRE(at != std::string::npos);
        text.replace(at, strlen(was), std::string(key) + " = 10\n");
    }
    write_file(f, text);
    REQUIRE(load() == 0);

    with_world([&] {
        CHECK(v(world.map[to].it) == (unsigned int)lamp);
        /* item lights and daylight are recomputed from the new state */
        CHECK(v(world.map[to].light) > to_light);
        CHECK(v(world.map[from].light) < from_light);
    });
}

TEST_SUITE_END();
