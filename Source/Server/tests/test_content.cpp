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
#include <functional>
#include <map>
#include <vector>

#include "storage/db/db.h"
#include "Common/placed_item.h"
#include "Common/placed_npc.h"
#include "Common/toml.h"
#include "storage/content.h"
#include "app/content_commands.h"
#include "app/cli.h"
#include "app/console.h"
#include "Common/area_text.h"
#include "Common/knowledge_text.h"
#include "Common/zone_text.h"
#include "storage/db/db_schema.h"
#include "storage/db/world_db.h"
#include "core/server.h"
#include "storage/storage.h"
#include "core/world.h"
#include "game/world/area.h"
#include "app/app.h"
#include "game/items/item_data.h"
#include "game/items/item_pool.h"
#include "core/helper.h"
#include "Common/itemdrivers.h"
#include "core/numbers.h"
#include "app/game.h"
#include "game/quests/quest_view.h"
#include "game/quests/quests.h"
#include "game/god/god.h"
#include "game/npc/lab9.h"
#include "game/world/populator.h"
#include "command_speaker.h"
#include "Common/tests/sprite_folder.h"
#include "fixture.h"
#include "knowledge_fixture.h"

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

int load(std::string *err = nullptr, std::string *out = nullptr)
{
    int rc = 0;
    std::string o, e = capture_stderr([&] { o = capture_stdout([&] { rc = cmd_load_content(nullptr); }); });

    if (out) {
        *out = o;
    }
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

/* ---- loading content files into a small world of the test's own ---- */

namespace {

constexpr int GROUND = 1001; /* any ground sprite: ground/plain */
constexpr int RAT = 100, SWORD = 200;

/* a directory with a world.db that holds what build() makes and nothing else, dumped to content/ (bare ground has no
   map file, so there are only a few files to read) */
struct SmallWorld {
    TempDir dir;
    Cwd cwd;

    explicit SmallWorld(const std::function<void()> &build = [] {}) : cwd(dir.path)
    {
        REQUIRE(world.create());
        game().item_pool.init();
        for (int m = 0; m < MAPX * MAPY; m++) {
            world.map[m].sprite = 0;
        }
        world.map[MAPX * MAPY - 1].sprite = GROUND; /* (a world.db with no map at all gets plain ground everywhere) */
        game().sprites.add(GROUND, "ground/plain");
        game().sprites.add(1, "characters/plain"); /* what the fixtures look like */
        define_char_template(RAT, {.name = "Rat", .alignment = -10});
        define_item_template(SWORD, {.name = "Sword", .value = 50});
        build();
        make_world_db();
        world.close();
        REQUIRE(dump() == 0);
    }
};

/* a thing without a kind that belongs to the world as it is built: it cannot be taken */
Item fixture_at(int x, int y, const char *name = "stone", int driver = 0)
{
    Item it = make_item({.name = name, .flags = IF_LOOK, .driver = driver, .x = x, .y = y});

    it->temp = 0; /* (the fixtures share one template, which is another thing by the time of the dump) */
    return it;
}

/* `was` in the file becomes `now` */
void edit(const fs::path &file, const std::string &was, const std::string &now)
{
    std::string text = read_file(file);
    const size_t at = text.find(was);

    INFO(file.string(), " has: ", was);
    REQUIRE(at != std::string::npos);
    write_file(file, text.replace(at, was.size(), now));
}

fs::path item_file(int in)
{
    char prefix[16];

    snprintf(prefix, sizeof(prefix), "%06d-", in);
    return file_for("content/items", prefix);
}

/* a field's line as a dump writes it */
std::string line_of(const char *field, int value)
{
    char buf[60];

    snprintf(buf, sizeof(buf), "\n%-19s = %d\n", field, value);
    return buf;
}

MapLegend legend_from(const fs::path &file)
{
    MapLegend legend;
    TomlTable t;
    std::string err;

    REQUIRE_MESSAGE(toml_parse(read_file(file), t, err), err);
    REQUIRE_MESSAGE(legend_from_toml(t, legend, err), err);
    return legend;
}

/* a file that is refused, with the reason (part of it), and the world as it was */
void refuses(const fs::path &file, const std::string &text, const std::string &why)
{
    std::string err;

    INFO(file.string(), ": ", text);
    write_file(file, text);
    CHECK(load(&err) == 1);
    INFO("it says ", err);
    CHECK(err.find(why) != std::string::npos);
    CHECK(err.find(file.filename().string()) != std::string::npos);
}

} // namespace

TEST_CASE("dump-content: a dump that cannot be written leaves the files that are there alone")
{
    SmallWorld w;
    const fs::path sword = file_for("content/item_templates", "0200-");
    std::string err;

    edit(sword, "\"Sword\"", "\"My own sword\"");
    fs::create_directories("content/areas.toml.tmp/in-the-way");
    err = capture_stderr([] { CHECK(dump() == 1); });
    CHECK(err.find("nothing was changed") != std::string::npos);
    CHECK(read_file(sword).find("My own sword") != std::string::npos);
    CHECK_FALSE(file_for("content/char_templates", "0100-").empty());
    for (const auto &e : fs::recursive_directory_iterator("content")) {
        const bool known = e.is_directory() || e.path().extension() == ".toml";

        INFO(e.path().string());
        CHECK(known);
    }

    fs::remove_all("content/areas.toml.tmp");
    write_file("content/item_templates/0999-gone.toml", "");
    REQUIRE(dump() == 0);
    CHECK(read_file(sword).find("My own sword") == std::string::npos);
    CHECK_FALSE(fs::exists("content/item_templates/0999-gone.toml")); /* not in the world */
}

TEST_CASE("loading: what the files say of templates and placed things is the world then, and what has no file is gone")
{
    int moved = 0, removed = 0;
    SmallWorld w([&] {
        define_char_template(RAT + 1, {.name = "Mouse"});
        moved = fixture_at(40, 41).nr();
        removed = fixture_at(50, 51).nr();
    });
    const int added = MAXITEM - 1;

    REQUIRE(fs::exists("content/char_templates/0100-rat.toml"));
    edit("content/char_templates/0100-rat.toml", "\"Rat\"", "\"Big Rat\"");
    edit("content/char_templates/0100-rat.toml", line_of("alignment", -10), line_of("alignment", -20));
    fs::remove(file_for("content/item_templates", "0200-"));
    fs::remove(file_for("content/char_templates", "0101-"));
    write_file("content/item_templates/0201-axe.toml", "used = 1\nname = \"Axe\"\n");
    edit(item_file(moved), line_of("x", 40), line_of("x", 42));
    fs::remove(item_file(removed));
    write_file("content/items/" + std::to_string(added) + "-sign.toml", "used = 1\nname = \"Sign\"\nx = 10\ny = 11\n");
    write_file("content/zones/00005-fen.toml", "name = \"Fen\"\n");
    std::string said;
    REQUIRE(load(nullptr, &said) == 0);
    INFO("it says ", said);
    CHECK(has(said, "2 templates changed or added, 2 deleted; 0 map chunks changed; 2 placed items changed or added, 1 "
                    "removed; 0 recipe files changed; 1 zones changed"));
    REQUIRE(load(nullptr, &said) == 0); /* once more: nothing is new */
    CHECK(has(said, "0 templates changed or added, 0 deleted; 0 map chunks changed; 0 placed items changed or added, 0 "
                    "removed; 0 recipe files changed; 0 zones changed"));
    with_world([&] {
        CHECK(std::string(world.char_templates[RAT].name) == "Big Rat");
        CHECK(world.char_templates[RAT].alignment == -20);
        CHECK(world.item_templates[SWORD].used == USE_EMPTY);
        CHECK(world.char_templates[RAT + 1].used == USE_EMPTY);
        CHECK(std::string(world.item_templates[SWORD + 1].name) == "Axe");
        CHECK(Item(moved)->x == 42);
        CHECK(Tile::at(40, 41)->it == 0u);
        CHECK(Tile::at(42, 41).item() == Item(moved));
        CHECK(Item(removed)->used == USE_EMPTY);
        CHECK(Tile::at(50, 51)->it == 0u);
        CHECK(std::string(Item(added)->name) == "Sign");
        CHECK(Tile::at(10, 11).item() == Item(added));
    });
}

TEST_CASE("loading: a placed thing of a kind has what its file says, the rest is the kind's, and is dumped the same")
{
    constexpr int SIGN = 210, DOOR = 211;
    SmallWorld w([] {
        game().sprites.add(1196, "things/sign");
        define_item_template(SIGN, {.name = "Sign", .flags = IF_LOOK, .value = 5, .sprite = 1196});
        define_item_template(DOOR, {.name = "Door", .flags = IF_LOOK | IF_MOVEBLOCK, .driver = IDR_DOOR});
    });
    const std::string bank = "# item 900 at 40,41\n" + line_of("temp", SIGN).substr(1) + line_of("x", 40).substr(1) +
                             line_of("y", 41).substr(1) +
                             "name                = \"Sign (Bank)\"\nown_data            = [\n  [3, 0],\n]\n";
    const std::string plain = "# item 901 at 42,41\n" + line_of("temp", SIGN).substr(1) + line_of("x", 42).substr(1) +
                              line_of("y", 41).substr(1);
    const std::string door = "# item 902 at 44,41\n" + line_of("temp", DOOR).substr(1) + line_of("x", 44).substr(1) +
                             line_of("y", 41).substr(1) + line_of("active", 1).substr(1);

    write_file("content/items/000900-sign-bank.toml", bank);
    write_file("content/items/000901-sign.toml", plain);
    write_file("content/items/000902-door.toml", door);
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(std::string(Item(900)->name) == "Sign (Bank)");
        CHECK(Item(900)->value == 5u);
        CHECK(Item(900)->temp == SIGN);
        CHECK(Item(900)->own == (OWN_NAME | own_slot(3)));
        CHECK(std::string(Item(901)->name) == "Sign");
        CHECK(Item(901)->own == 0u);
        CHECK_FALSE(Item(902).has(IF_MOVEBLOCK)); /* it stands open */
        Item(901)->current_damage = 7;            /* what happens in the game is not content */
        Item(901)->data[1] = 8;
    });
    /* the kind changes: so do its things, but for what is their own */
    edit("content/item_templates/0210-sign.toml", "\"Sign\"", "\"Board\"");
    edit("content/item_templates/0210-sign.toml", line_of("value", 5), line_of("value", 6));
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(std::string(Item(900)->name) == "Sign (Bank)");
        CHECK(Item(900)->value == 6u);
        CHECK(std::string(Item(901)->name) == "Board");
        CHECK(Item(901)->value == 6u);
        Item(901)->current_damage = 7;
        Item(901)->data[1] = 8;
    });
    REQUIRE(dump() == 0);
    CHECK(read_file("content/items/000900-sign-bank.toml") == bank);
    CHECK(read_file("content/items/000901-board.toml") == plain);
    CHECK(read_file("content/items/000902-door.toml") == door);
}

TEST_CASE("loading: a placed NPC is a template of its own that respawns, made of its kind and its own values, and is "
          "dumped the same")
{
    SmallWorld w;
    const auto placed = [](int number, int x, const std::string &more) {
        return "# NPC " + std::to_string(number) + " at " + std::to_string(x) + ",41\n" +
               line_of("temp", RAT).substr(1) + line_of("x", x).substr(1) + line_of("y", 41).substr(1) + more;
    };
    const std::string plain = placed(300, 40, "");
    const std::string king = placed(301, 42,
                                    line_of("npc_rest_pos", 0).substr(1) + line_of("npc_rest_dir", 3).substr(1) +
                                            "name                = \"Rat King\"\n" + line_of("gold", 0).substr(1));

    write_file("content/npcs/0300-rat.toml", plain);
    write_file("content/npcs/0301-rat-king.toml", king);
    REQUIRE(load() == 0);
    with_world([&] {
        const struct character &rat = world.char_templates[300], &his = world.char_templates[301];

        CHECK(std::string(rat.name) == "Rat");
        CHECK(rat.alignment == -10);
        CHECK(rat.temp == RAT);
        CHECK(rat.own == 0u);
        CHECK((rat.flags & CF_RESPAWN) != 0);
        CHECK(rat.x == 40);
        CHECK(rat.npc.rest_pos == 40 + 41 * MAPX);
        CHECK(std::string(his.name) == "Rat King");
        CHECK(his.own == (npc_own_bit("name") | npc_own_bit("gold")));
        CHECK(his.npc.rest_pos == 0);
        CHECK(his.npc.rest_dir == 3);
        CHECK((world.char_templates[RAT].flags & CF_RESPAWN) == 0); /* the kind stands nowhere */
        world.char_templates[300].points_tot = 77;                  /* what a reset works out is not content */
    });
    /* the kind changes: so do its NPCs, but for what is their own */
    edit("content/char_templates/0100-rat.toml", "\"Rat\"", "\"Mouse\"");
    edit("content/char_templates/0100-rat.toml", line_of("alignment", -10), line_of("alignment", -20));
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(std::string(world.char_templates[300].name) == "Mouse");
        CHECK(world.char_templates[300].alignment == -20);
        CHECK(std::string(world.char_templates[301].name) == "Rat King");
        CHECK(world.char_templates[301].alignment == -20);
        world.char_templates[300].points_tot = 77;
    });
    REQUIRE(dump() == 0);
    CHECK(read_file("content/npcs/0300-mouse.toml") == plain);
    CHECK(read_file("content/npcs/0301-rat-king.toml") == king);
    CHECK_FALSE(fs::exists("content/npcs/0300-rat.toml"));
    CHECK(file_for("content/char_templates", "0300-").empty());
    fs::remove("content/npcs/0301-rat-king.toml");
    REQUIRE(load() == 0);
    with_world([&] { CHECK(world.char_templates[301].used == USE_EMPTY); });
}

TEST_CASE("loading: one bad file is refused by its name, and nothing of the others arrives")
{
    int stone = 0;
    SmallWorld w([&] { stone = fixture_at(40, 41).nr(); });

    edit("content/char_templates/0100-rat.toml", "\"Rat\"", "\"Big Rat\"");
    const auto before = dat_files(w.dir.path);
    const struct {
        const char *file, *text, *why;
    } rows[] = {
            {"content/item_templates/0001-x.toml", "used = 1\nnmae = \"typo\"\n", "unknown key nmae"},
            {"content/item_templates/0001-x.toml", "used = 0\n", "used is 0"},
            {"content/item_templates/9999-x.toml", "used = 1\n", "number out of range"},
            {"content/char_templates/0001-x.toml", "used = \n", "line 1"},
            {"content/items/000900-x.toml", "used = 1\nx = 40\ny = 41\n", "on the same tile"},
            {"content/items/000900-x.toml", "used = 1\n", "on the map"},
            {"content/items/000900-x.toml", "used = 1\nx = 1024\ny = 9\n", "on the map"},
            {"content/items/000900-x.toml", "used = 1\nx = 9\ny = 1024\n", "on the map"},
            {"content/items/000000-x.toml", "used = 1\nx = 9\ny = 9\n", "number out of range"},
            {"content/zones/00000-x.toml", "name = \"x\"\n", "out of range"},
            {"content/zones/65536-x.toml", "name = \"x\"\n", "out of range"},
            {"content/items/000900-x.toml", "used = 1\nx = 9\ny = 9\ncarried = 3\n", "not carried"},
            {"content/items/000900-x.toml", "used = 1\nx = 9\ny = 9\ndriver = 7\n", "a tombstone is not content"},
            {"content/items/000900-x.toml", "temp = 777\nx = 9\ny = 9\n", "there is no item template 777"},
            {"content/items/000900-x.toml", "temp = -1\nx = 9\ny = 9\n", "there is no item template -1"},
            {"content/items/000900-x.toml", "temp = 200\nx = 9\ny = 9\nvalue = 3\n", "value: a placed item"},
            {"content/char_templates/0300-x.toml", "used = 1\ntemp = 100\n", "only a placed NPC (npcs/) has a kind"},
            {"content/char_templates/0100-x.toml", "used = 1\n", "number 100 also in "},
            {"content/npcs/0300-x.toml", "x = 9\ny = 9\n", "there is no character template 0"},
            {"content/npcs/0300-x.toml", "temp = 777\nx = 9\ny = 9\n", "there is no character template 777"},
            {"content/npcs/0300-x.toml", "temp = 100\nx = 9\n", "must stand on the map"},
            {"content/npcs/0300-x.toml", "temp = 100\nx = 9\ny = 1024\n", "must stand on the map"},
            {"content/npcs/0300-x.toml", "temp = 100\nx = 9\ny = 9\nsprite = \"characters/plain\"\n",
             "sprite: a placed NPC"},
            {"content/npcs/0100-x.toml", "temp = 100\nx = 9\ny = 9\n", "is also a character template's"},
            {"content/map/00-00.toml", "zone = [[1, 2]]\n", "32"},
            {"content/map/031-31.toml", "", "the same part of the map as "}};

    for (const auto &r : rows) {
        refuses(r.file, r.text, r.why);
        fs::remove(r.file);
    }
    CHECK(dat_files(w.dir.path) == before);
    REQUIRE(fs::exists("content/map/31-31.toml"));
    REQUIRE(load() == 0);
    with_world([&] { CHECK(std::string(world.char_templates[RAT].name) == "Big Rat"); });
    fs::rename("content", "elsewhere");
    std::string err;
    CHECK(load(&err) == 1);
    CHECK(has(err, "no content directory"));
}

TEST_CASE("loading: a spawner keeps the characters it made")
{
    /* they are the world's state: from the files they would come back as of the day of the dump, and the spawner would
       make new ones beside the old */
    const struct {
        int driver, first, last;
    } rows[] = {{IDR_GREENBALL, 1, 3}, {IDR_SPIDERWEB, 1, 3}, {IDR_PENTAGRAM, 1, 3}, {IDR_GRAVE, 0, 0}, {0, 1, 0}};
    std::vector<int> made;
    SmallWorld w([&] {
        for (const auto &r : rows) {
            made.push_back(fixture_at(40 + 2 * (int)made.size(), 40, "spawner", r.driver).nr());
        }
    });

    with_world([&] {
        for (int in : made) {
            for (unsigned g = 0; g < 4; g++) {
                Item(in)->data[g] = 100 + g;
            }
        }
    });
    REQUIRE(load() == 0);
    with_world([&] {
        for (size_t k = 0; k < made.size(); k++) {
            for (int g = 0; g < 4; g++) {
                INFO("kind ", rows[k].driver, " slot ", g);
                const bool keeps = g >= rows[k].first && g <= rows[k].last;
                CHECK(Item(made[k])->data[g] == (keeps ? 100u + (unsigned)g : 0u)); /* the rest is content */
            }
        }
    });
}

TEST_CASE("loading: tombstones are the world's: they stay, make room for the files' things, and are never dumped")
{
    int in_number = 0, in_tile = 0;
    SmallWorld w([&] {
        define_item_template(IT_TOMBSTONE, {.name = "Tombstone", .flags = IF_LOOK, .driver = IDR_TOMB});
        in_number = fixture_at(40, 40).nr();
        in_tile = fixture_at(44, 40).nr();
    });
    int plain = 0, tile = 0;

    with_world([&] {
        game().item_pool.init();
        auto tomb = [](unsigned body, int x, int y) {
            Item t = Item::create(IT_TOMBSTONE);
            REQUIRE(t);
            TombData(t).set_body(body);
            REQUIRE(t.drop_at(x, y));
            return t;
        };
        auto vanish = [](int in) {
            Tile::at(Item(in)->x, Item(in)->y)->it = 0;
            Item(in)->used = USE_EMPTY;
        };
        plain = tomb(1001, 60, 60).nr();
        vanish(in_number); /* its number goes to a tombstone, */
        Item b = tomb(1002, 70, 60);
        Item(in_number).rec() = b.rec();
        Tile::at(70, 60)->it = (unsigned)in_number;
        b->used = USE_EMPTY;
        vanish(in_tile); /* and on the other's place lies one */
        Item c = tomb(1003, 44, 40);
        if (c.nr() == in_tile) { /* (with a number of its own) */
            Item(MAXITEM - 5).rec() = c.rec();
            c->used = USE_EMPTY;
            c = Item(MAXITEM - 5);
            Tile::at(44, 40)->it = (unsigned)c.nr();
        }
        tile = c.nr();
    });
    REQUIRE(load() == 0);
    with_world([&] {
        int found[3] = {0, 0, 0};
        for (Item it : Item::all()) {
            if (it->driver == IDR_TOMB) {
                const unsigned body = TombData(it).body();
                REQUIRE(body >= 1001);
                REQUIRE(body <= 1003);
                found[body - 1001] = it.nr();
                CHECK(Tile::at(it->x, it->y)->it == (unsigned)it.nr());
            }
        }
        CHECK(found[0] == plain);
        CHECK(found[1] != 0);
        CHECK(found[1] != in_number); /* it gave the number back */
        CHECK(Tile::at(70, 60)->it == (unsigned)found[1]);
        CHECK(found[2] == tile);
        CHECK(std::string(Item(in_number)->name) == "stone");
        CHECK(Tile::at(40, 40).item() == Item(in_number));
        CHECK(Tile::at(44, 40).item() == Item(in_tile));
    });
    REQUIRE(dump() == 0);
    int files = 0;
    for (const auto &e : fs::directory_iterator("content/items")) {
        files++;
        CHECK(read_file(e.path()).find(line_of("driver", IDR_TOMB)) == std::string::npos);
    }
    CHECK(files == 2);
}

TEST_CASE(
        "loading: what can be taken in a place where nothing despawns is the world's, elsewhere the files' word counts")
{
    SmallWorld w([] {
        for (int x = 60; x < 64; x++) {
            Tile::at(x, 60)->flags |= MF_NOEXPIRE;
        }
        fixture_at(62, 60); /* cannot be taken: content even there */
    });
    int kept = 0, gone = 0;

    with_world([&] {
        game().item_pool.init();
        kept = make_item({.name = "loot", .x = 60, .y = 60}).nr();
        gone = make_item({.name = "loot", .x = 70, .y = 60}).nr();
    });
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(Tile::at(60, 60).item() == Item(kept));
        CHECK(Item(kept)->used == USE_ACTIVE);
        CHECK(Item(gone)->used == USE_EMPTY);
        CHECK(Tile::at(70, 60)->it == 0u);
        CHECK(Tile::at(62, 60).item());
    });
    REQUIRE(dump() == 0);
    int files = 0;
    for (const auto &e : fs::directory_iterator("content/items")) {
        files++;
        CHECK(read_file(e.path()).find("loot") == std::string::npos);
    }
    CHECK(files == 1);
    refuses("content/items/000900-loot.toml",
            "used = 1\nflags = " + std::to_string((unsigned long long)IF_TAKE) + "\nx = 61\ny = 60\n", "no-despawn");
}

TEST_CASE("loading: a thing somebody carries under a file's number gets another number, wherever he has it")
{
    const char *const places[] = {"backpack", "worn", "spell", "depot", "hand"};
    constexpr int N = 5;
    int slot[N] = {}, holder[N] = {};
    SmallWorld w([&] {
        for (int k = 0; k < N; k++) {
            slot[k] = fixture_at(40 + 2 * k, 40).nr();
            holder[k] = make_player({.name = "Ann", .x = 50 + 2 * k, .y = 50}).nr();
        }
    });
    auto place = [&](int k) -> unsigned & {
        Character c(holder[k]);

        return k == 0   ? c->item[MAXINV - 1]
               : k == 1 ? c->worn[MAXWORN - 1]
               : k == 2 ? c->spell[MAXSPELL - 1]
               : k == 3 ? c->depot[MAXDEPOT - 1]
                        : c.rec().citem;
    };

    with_world([&] {
        for (int k = 0; k < N; k++) {
            Tile::at(40 + 2 * k, 40)->it = 0;
            Item(slot[k])->carried = (unsigned short)holder[k];
            Item(slot[k])->x = Item(slot[k])->y = 0;
            copy_text(Item(slot[k])->name, places[k]);
            place(k) = (unsigned)slot[k];
        }
    });
    REQUIRE(load() == 0);
    with_world([&] {
        for (int k = 0; k < N; k++) {
            INFO("in his ", places[k]);
            const int now = (int)place(k);
            CHECK(now != slot[k]);
            CHECK(std::string(Item(now)->name) == places[k]);
            CHECK(Item(now)->carried == holder[k]);
            CHECK(std::string(Item(slot[k])->name) == "stone");
            CHECK(Item(slot[k])->carried == 0);
            CHECK(Tile::at(40 + 2 * k, 40).item() == Item(slot[k]));
        }
    });
}

TEST_CASE("loading: a file's number that is taken by a thing nobody carries and that lies nowhere is refused")
{
    int stone = 0;
    SmallWorld w([&] { stone = fixture_at(40, 40).nr(); });

    with_world([&] {
        Tile::at(40, 40)->it = 0;
        Item(stone)->x = Item(stone)->y = 0;
        copy_text(Item(stone)->name, "lost");
    });
    const auto before = dat_files(w.dir.path);
    std::string err;
    CHECK(load(&err) == 1);
    CHECK(has(err, "item " + std::to_string(stone) + " is in use elsewhere (not carried by a character)"));
    CHECK(dat_files(w.dir.path) == before);
}

TEST_CASE("loading: the light of a moved lamp goes with it")
{
    int lamp = 0;
    SmallWorld w([&] {
        Item it = fixture_at(40, 40, "lamp");
        it->light[0] = 50;
        game().populator.init_lights();
        lamp = it.nr();
    });

    with_world([] { CHECK(Tile::at(40, 40)->light == 50); });
    edit(item_file(lamp), line_of("x", 40), line_of("x", 80));
    REQUIRE(load() == 0);
    with_world([] {
        CHECK(Tile::at(40, 40)->light == 0);
        CHECK(Tile::at(80, 40)->light == 50);
    });
}

TEST_CASE("loading: decorations and what tables do to the items on them are lists in a chunk's file")
{
    SmallWorld w([] {
        game().sprites.add(16554, "things/shield");
        Tile::at(100, 5)->sprite = GROUND;
        Tile::at(6, 5)->decor = 16554;
        Tile::at(6, 5)->decor_x = -16;
        Tile::at(6, 5)->decor_y = 8;
        Tile::at(7, 5)->item_y = -20;
        Tile::at(8, 5)->decor_x = 9; /* a shift of no decoration means nothing */
    });
    const fs::path file = "content/map/00-00.toml";
    const std::string text = read_file(file);

    /* the ground is 1 in the files, the shield 2 */
    CHECK(has(text, "decor = [\n  [6, 5, 2, -16, 8],\n]\n"));
    CHECK(has(text, "item_shift = [\n  [7, 5, 0, -20],\n]\n"));
    CHECK_FALSE(has(read_file("content/map/03-00.toml"), "decor"));

    const size_t lists = text.find("# x, y in the chunk");
    REQUIRE(lists != std::string::npos);
    write_file(file, text.substr(0, lists) + "decor = [[7, 5, 1, 127, -128]]\n");
    REQUIRE(load() == 0);
    with_world([] {
        CHECK(Tile::at(6, 5)->decor == 0);
        CHECK(Tile::at(6, 5)->decor_x == 0);
        CHECK(Tile::at(7, 5)->decor == GROUND);
        CHECK(Tile::at(7, 5)->decor_x == 127);
        CHECK(Tile::at(7, 5)->decor_y == -128);
        CHECK(Tile::at(7, 5)->item_y == 0);
    });
    for (const char *bad : {"decor = [[32, 5, 2, 0, 0]]", "decor = [[7, -1, 2, 0, 0]]", "decor = [[7, 5, 0, 0, 0]]",
                            "decor = [[7, 5, 65536, 0, 0]]", "decor = [[7, 5, 1001, 128, 0]]", "decor = [[7, 5, 2, 0]]",
                            "decor = [[7, 5, 1001, 0, 0], [7, 5, 1001, 0, 0]]", "decor = [7, 5, 2, 0, 0]", "decor = 7",
                            "item_shift = [[7, 5, 0, -129]]", "item_shift = [[7, 5, 2, 0, 0]]"}) {
        CAPTURE(bad);
        write_file(file, text.substr(0, lists) + bad + "\n");
        CHECK(load() != 0);
    }
}

TEST_CASE("loading: the map's zones are a layer of a chunk's file, which only a chunk with a zone has")
{
    SmallWorld w([] {
        Tile::at(5, 5)->sprite = Tile::at(100, 5)->sprite = GROUND;
        Tile::at(6, 5)->zone = 7;
        Tile::at(7, 5)->zone = 9;
    });
    auto zone = [](int x) {
        return (int)Tile::at(x, 5)->zone;
    };
    const fs::path file = "content/map/00-00.toml", other = "content/map/03-00.toml";
    std::string text = read_file(file);
    const size_t layer = text.find("zone = [");

    REQUIRE(layer != std::string::npos);
    CHECK(read_file(other).find("zone = [") == std::string::npos);
    size_t maps = 0;
    for (const auto &e : fs::directory_iterator("content/map")) {
        maps += e.path().filename() != MAP_LEGEND_FILE;
    }
    CHECK(maps == 3); /* these and the far corner's; a chunk with nothing on it has no file */

    const size_t seven = text.find('7', layer);
    REQUIRE(seven != std::string::npos);
    write_file(file, std::string(text).replace(seven, 1, "8"));
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(zone(5) == 0);
        CHECK(zone(6) == 8);
        CHECK(zone(7) == 9);
    });
    write_file(file, text.substr(0, layer)); /* without the layer there is no zone */
    REQUIRE(load() == 0);
    with_world([&] {
        CHECK(zone(6) == 0);
        CHECK(Tile::at(5, 5)->sprite == GROUND);
    });
    fs::remove(file); /* and without the file it is bare ground */
    REQUIRE(load() == 0);
    with_world([] {
        CHECK(Tile::at(5, 5)->sprite == 0);
        CHECK(Tile::at(100, 5)->sprite == GROUND);
    });
}

TEST_CASE("loading: a zone for each file, by the number in its name")
{
    SmallWorld w([] { game().zones.list = {{3, "Fen", {{ZE_FOG, 60}}}}; });

    write_file(file_for("content/zones", "00003-"), "name = \"Edited\"\neffects = [[\"fog\", 25]]\n");
    write_file("content/zones/00777-the-moor.toml", "# a comment\nname = \"The \\\"Moor\\\"\"\n");
    REQUIRE(load() == 0);
    with_world([] {
        REQUIRE(game().zones.list.size() == 2);
        CHECK(game().zones.find(3)->name == "Edited");
        CHECK(game().zones.find(3)->effect(ZE_FOG)->strength == 25);
        CHECK(game().zones.find(777)->name == "The \"Moor\"");
        CHECK(game().zones.find(777)->effects.empty());
    });
    fs::remove("content/zones/00777-the-moor.toml");
    REQUIRE(load() == 0);
    refuses("content/zones/00009-bad.toml", "name = \"x\"\neffects = [[\"lava\", 5]]\n", "effects");
    with_world([] {
        CHECK(game().zones.list.size() == 1);
        CHECK(game().zones.find(3)->name == "Edited");
    });
}

TEST_CASE("loading: areas.toml holds the areas; without it they stay as they are")
{
    SmallWorld w([] { game().areas.list.clear(); });

    write_file("content/areas.toml",
               "areas = [\n  [10, 20, 30, 40, \"The Moor\", 1],\n  [0, 0, 1023, 1023, \"Everywhere\", 0],\n]\n");
    REQUIRE(load() == 0);
    with_world([] {
        REQUIRE(game().areas.list.size() == 2);
        CHECK(game().areas.list[0].name == "The Moor");
        CHECK(game().areas.list[0].x2 == 30);
        CHECK(game().areas.names_at(15, 25) == "The Moor, Everywhere");
    });
    REQUIRE(dump() == 0); /* world.db keeps them: a dump writes them again */
    CHECK(read_file("content/areas.toml").find("Everywhere") != std::string::npos);
    refuses("content/areas.toml", "areas = [[5, 5, 4, 9, \"x\", 0]]\n", "areas.toml");
    fs::remove("content/areas.toml");
    REQUIRE(load() == 0);
    with_world([] { CHECK(game().areas.list.size() == 2); });
}

TEST_CASE("loading: the world learns its sprites' names from the folder beside the content, and keeps them without it")
{
    SmallWorld w([] { game().sprites.add(3, "items/old"); });
    const auto picture = [](const std::string &name) {
        write_file(new_sprite("sprites", name), "");
    };
    std::string err, out;

    REQUIRE(load(nullptr, &out) == 0);
    CHECK(out.find("No folder of sprites was found") != std::string::npos);
    with_world([] { CHECK(game().sprites.name(3) == "items/old"); });

    picture("ground/plain");
    picture("characters/plain/stand/down.1");
    picture("characters/plain/walk/down.1");
    picture("items/sword.1");
    picture("items/sword.2");
    REQUIRE(load(nullptr, &out) == 0);
    CHECK(out.find("; 3 sprites changed.") != std::string::npos); /* two are new, one is gone */
    CHECK(out.find("No folder") == std::string::npos);
    with_world([] {
        CHECK(game().sprites.names() ==
              std::map<int, std::string>{{1, "characters/plain"}, /* one number for all he does */
                                         {GROUND, "ground/plain"},
                                         {GROUND + 1, "items/sword.1"},
                                         {GROUND + 2, "items/sword.2"}});
    });
    REQUIRE(load(nullptr, &out) == 0);
    CHECK(out.find("; 0 sprites changed.") != std::string::npos);

    write_file("sprites/items/sword.toml", "light = \"no such thing\"\n");
    CHECK(load(&err) == 1);
    CHECK(err.find("items/sword.toml: light") != std::string::npos);
    with_world([] { CHECK(game().sprites.number("items/sword.1") == GROUND + 1); });
}

TEST_CASE("loading: the files name their sprites; the world has numbers for them, and says the names again in a dump")
{
    constexpr int DOOR = 210, POTION = 211;
    SmallWorld w([] {
        for (const auto &[number, name] : std::map<int, std::string>{{7, "things/door.shut"},
                                                                     {8, "things/door.open"},
                                                                     {40000, "characters/rat"},
                                                                     {9, "icons/potion"}}) {
            game().sprites.add(number, name);
        }
        CharTemplate(RAT)->sprite = 40000;
        define_item_template(DOOR, {.name = "Door", .sprite = 7, .sprite_active = 8});
        define_item_template(POTION, {.name = "Potion", .sprite_active = 9});
        ItemTemplate(POTION)->sprite[0] = 0;
        ItemTemplate(POTION)->sprite_override = 40000;
    });
    const std::string rat = read_file("content/char_templates/0100-rat.toml"),
                      door = read_file("content/item_templates/0210-door.toml"),
                      potion = read_file("content/item_templates/0211-potion.toml");

    CHECK(rat.find("\nsprite              = \"characters/rat\"\n") != std::string::npos);
    CHECK(door.find("\nsprite              = [\"things/door.shut\", \"things/door.open\"]\n") != std::string::npos);
    CHECK(potion.find("\nsprite              = [\"\", \"icons/potion\"]\n") != std::string::npos);
    CHECK(potion.find("\nsprite_override     = \"characters/rat\"\n") != std::string::npos);

    edit("content/item_templates/0210-door.toml", "\"things/door.shut\", \"things/door.open\"",
         "\"things/door.open\", \"\"");
    REQUIRE(load() == 0);
    with_world([] {
        CHECK(ItemTemplate(DOOR)->sprite[0] == 8);
        CHECK(ItemTemplate(DOOR)->sprite[1] == 0);
        CHECK(ItemTemplate(POTION)->sprite[1] == 9);
        CHECK(ItemTemplate(POTION)->sprite_override == 40000);
        CHECK(CharTemplate(RAT)->sprite == 40000);
    });
}

TEST_CASE("loading: a sprite that is not there, or that nobody can look like, is refused with its line")
{
    SmallWorld w([] { game().sprites.add(7, "things/door"); });
    const std::string kind = "used = 1\nname = \"X\"\n";

    refuses("content/item_templates/0300-x.toml", kind + "sprite = [\"things/door\",\n  \"things/dor\"]\n",
            "line 4: sprite: there is no sprite things/dor");
    refuses("content/item_templates/0300-x.toml", kind + "sprite = [7, 0]\n",
            "line 3: sprite: expected the names of 2 sprites");
    refuses("content/item_templates/0300-x.toml", kind + "sprite = [\"things/door\"]\n", "expected the names of 2");
    refuses("content/item_templates/0300-x.toml", kind + "sprite_override = \"things/door\"\n",
            "sprite_override: things/door is not a character");
    fs::remove("content/item_templates/0300-x.toml");
    refuses("content/char_templates/0300-x.toml", kind + "sprite = 7\n",
            "line 3: sprite: expected the name of a sprite");
    refuses("content/char_templates/0300-x.toml", kind + "sprite = \"things/door\"\n",
            "sprite: things/door is not a character");
    fs::remove("content/char_templates/0300-x.toml");
    CHECK(load() == 0);
}

TEST_CASE("loading: the map's files have numbers of their own, and a dump keeps those they have")
{
    const auto chunk = "content/map/" + chunk_file_name(MAPX / CHUNK_TILES - 1, MAPY / CHUNK_TILES - 1);
    const auto legend = "content/map/legend.toml";
    SmallWorld w([] {
        game().sprites.add(5, "scenery/tree");
        Tile::at(3, 4)->fsprite = 5;
    });

    CHECK(legend_from(legend) == MapLegend{{1, "scenery/tree"}, {2, "ground/plain"}});
    /* the same map with other numbers: 5 is the ground, 7 the tree */
    write_file(legend, "5 = \"ground/plain\"\n7 = \"scenery/tree\"\n");
    edit("content/map/00-00.toml", " 1,", " 7,");
    edit(chunk, "2]", "5]");
    REQUIRE(load() == 0);
    with_world([] {
        CHECK(Tile::at(3, 4)->fsprite == 5);
        CHECK(Tile::at(MAPX - 1, MAPY - 1)->sprite == GROUND);
        Tile::at(3, 5)->decor = GROUND;
        game().sprites.add(7, "things/shield"); /* the files have that number for the tree */
        Tile::at(3, 6)->decor = 7;
    });
    REQUIRE(dump() == 0);
    CHECK(legend_from(legend) == MapLegend{{1, "things/shield"}, {5, "ground/plain"}, {7, "scenery/tree"}});
    CHECK(read_file("content/map/00-00.toml").find("  [3, 5, 5, 0, 0],\n  [3, 6, 1, 0, 0],\n") != std::string::npos);

    refuses(legend, "1 = \"scenery/tree\"\n", "legend.toml has no line for");
    refuses(legend, "1 = \"scenery/tre\"\n", "1: there is no sprite scenery/tre");
    refuses(legend, "1 = \"scenery/tree\"\n2 = \"scenery/tree\"\n", "line 2: 2: the number or scenery/tree has a line");
    refuses(legend, "0 = \"scenery/tree\"\n", "line 1: 0: expected a number");
}

TEST_CASE("dump-content: a sprite without a name is said, and no file changes")
{
    SmallWorld w;
    const std::string sword = "content/item_templates/0200-sword.toml", before = read_file(sword);

    with_world([] {
        ItemTemplate(SWORD)->sprite[0] = 77;
        ItemTemplate(SWORD)->value = 51;
    });
    CHECK(dump() == 1);
    CHECK(read_file(sword) == before);
    with_world([] {
        ItemTemplate(SWORD)->sprite[0] = 0;
        Tile::at(3, 4)->sprite = 77;
    });
    CHECK(dump() == 1);
    CHECK(read_file(sword) == before);
}

TEST_CASE("loading: without a folder of sprites, and in a world that knows none, nothing can be loaded")
{
    SmallWorld w;
    std::string err;

    with_world([] { game().sprites = {}; });
    CHECK(load(&err) == 1);
    CHECK(err.find("there is no folder of sprites beside it") != std::string::npos);
}

TEST_CASE("loading: a quest for each file; what the players did stays, but not with a quest that is gone")
{
    const Character player(3);
    SmallWorld w([] {
        Quest q;

        game().areas.list = {{0, 0, 90, 90, "The Cellar", 1}};
        q.number = 7;
        q.title = "Rats";
        q.giver = q.ender = RAT + 1;
        q.offer = "Kill them.";
        q.done = "Thanks.";
        q.objectives = {{.goal = QuestGoal::kill, .text = "Rats killed", .count = 8, .kinds = {RAT}}};
        q.rewards = {{QuestGift::item, SWORD, 1}};
        define_char_template(RAT + 1, {.name = "Ann"});
        CharTemplate(RAT + 1)->temp = RAT;
        CharTemplate(RAT + 1)->x = CharTemplate(RAT + 1)->y = 30;
        CharTemplate(RAT + 1)->flags |= CF_RESPAWN;
        game().quests->book = QuestBook({q});
        game().quests->log.entry(Character(3), 7) = {.quest = 7, .underway = true, .counts = {5}};
        game().quests->log.entry(Character(3), 8).times_done = 1;
    });
    const fs::path file = file_for("content/quests", "0007-");
    const std::string text = read_file(file);
    std::string said;

    CHECK(has(text, "giver = 101 # Ann\n"));
    CHECK(has(text, "[\"item\", 200], # Sword\n"));
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 0 quests changed"));

    write_file("content/quests/0007-rats.toml", "title = \"More rats\"\n" + text.substr(text.find("giver")));
    write_file("content/quests/0009-new.toml", text);
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 2 quests changed"));
    with_world([&] {
        REQUIRE(game().quests->book.all().size() == 2);
        CHECK(game().quests->book.find(7)->title == "More rats");
        REQUIRE(game().quests->log.find(player, 7));
        CHECK(game().quests->log.find(player, 7)->counts == std::vector<int>{5});
        CHECK(game().quests->log.find(player, 8) == nullptr);
    });
    refuses("content/quests/0011-bad.toml", "title = \"x\"\ngiver = 100\n", "no such NPC"); /* a kind */
    fs::remove("content/quests/0011-bad.toml");
    write_file("content/quests/0012-bad.toml", text + "after = [55]\n");
    CHECK(load(&said) == 1);
    CHECK(has(said, "quest 12 names quest 55"));
    fs::remove("content/quests/0012-bad.toml");
    fs::remove("content/quests/0007-rats.toml");
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 1 quests changed"));
    with_world([&] { CHECK(game().quests->log.of(player).empty()); });
}

TEST_CASE("loading: what the NPCs know is what the files say, an answer for an NPC of a kind there is")
{
    SmallWorld w([] {
        game().knowledge = a_little_knowledge();
        for (KnowledgeTopic &topic : game().knowledge.topics) {
            for (KnowledgeAnswer &a : topic.answers) {
                a.npc = a.npc ? RAT : 0;
            }
        }
    });
    const fs::path file = file_for("content/knowledge", "0015-");
    std::string said;

    CHECK(has(read_file(file), "name = \"Mine\"\n"));
    CHECK(has(read_file(file_for("content/knowledge", "0004-")), "\"npc\", " + std::to_string(RAT) + "], # Rat\n"));
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 0 knowledge files changed"));
    write_file(file,
               "name = \"Mine\"\nanswers = [[[\"!gold\"], \"All gone.\", \"npc\", " + std::to_string(RAT) + "]]\n");
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 1 knowledge files changed"));
    with_world([&] {
        const KnowledgeTopic *mine = game().knowledge.topic(TOPIC_MINE);

        REQUIRE(mine);
        REQUIRE(mine->answers.size() == 1);
        CHECK(mine->answers[0].text == "All gone.");
        CHECK(mine->answers[0].npc == RAT);
    });
    refuses(file, "name = \"Mine\"\nanswers = [[[\"!gold\"], \"All gone.\", \"npc\", 1234]]\n",
            "there is no character template 1234");
    refuses(file, "name = \"Mine\"\nanswers = [[[\"!goodbye\"], \"All gone.\"]]\n", "is never heard");
}

TEST_CASE("loading: the small tables are what the files say, with templates there are")
{
    SmallWorld w([] { game().tables.labyrinth = {{50, 60, RAT}}; });
    const fs::path file = "content/tables/labyrinth.toml";
    std::string said;

    CHECK(has(read_file(file), "[50, 60, " + std::to_string(RAT) + "], # Rat\n"));
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 0 files of tables changed"));
    write_file(file, "parts = [[70, 80, 0]]\n");
    REQUIRE(load(nullptr, &said) == 0);
    CHECK(has(said, "; 1 files of tables changed"));
    with_world([] { CHECK(game().tables.labyrinth == std::vector<LabyrinthPart>{{70, 80, 0}}); });
    refuses(file, "parts = [[70, 80, 1234]]\n", "there is no character template 1234");
}

/* ---- the zone and area files by themselves ---- */

namespace {

/* what is wrong with a zone's file, "" when nothing is; the zone goes to z */
std::string read_zone(const std::string &text, int id, Zone &z)
{
    TomlTable t;
    std::string err;

    if (!toml_parse(text, t, err)) {
        return "toml: " + err;
    }
    z = Zone{};
    return zone_from_toml(t, id, z, err) ? "" : err.empty() ? "?" : err;
}

} // namespace

TEST_CASE("a zone's file: name, effects and the weather of the seasons, and the same again when it is written")
{
    Zone z, again;

    REQUIRE(read_zone("name = \"The Moor\"\neffects = [[\"fog\", 20]]\nwinter = [\n  [4, 2, 8, [\"snow\", 30, 90], "
                      "[\"clouds\", 60, 90]],\n  [2, 3, 3],\n]\nspring = [\n  [1, 1, 240, [\"rain\", 0, 100]],\n]\n",
                      7, z)
                    .empty());
    CHECK(z.name == "The Moor");
    CHECK(z.effect(ZE_FOG)->strength == 20);
    CHECK(z.climate[(size_t)Season::summer].empty());
    CHECK(z.climate[(size_t)Season::spring].size() == 1);
    REQUIRE(z.climate[(size_t)Season::winter].size() == 2);
    const WeatherSpell &w = z.climate[(size_t)Season::winter][0];
    CHECK(w.weight == 4);
    CHECK(w.hours_lo == 2);
    CHECK(w.hours_hi == 8);
    REQUIRE(w.effects.size() == 2);
    CHECK(w.effects[0].kind == ZE_CLOUDS); /* by kind */
    CHECK(w.effects[1].kind == ZE_SNOW);
    CHECK(w.effects[1].lo == 30);
    CHECK(w.effects[1].hi == 90);
    CHECK(z.climate[(size_t)Season::winter][1].effects.empty());
    REQUIRE(read_zone(zone_toml(z), 7, again).empty());
    CHECK(again == z);
}

TEST_CASE("a zone's file: what is wrong is refused")
{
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
    Zone z;

    for (const char *text : bad) {
        INFO("the file ", text);
        const std::string why = read_zone(text, 7, z);
        CHECK(why != "");
        CHECK(why.rfind("toml: ", 0) != 0); /* a well-formed file, refused for what it says */
    }
    for (auto [id, good] : {std::pair{0, false}, {1, true}, {65535, true}, {65536, false}}) {
        INFO("number ", id);
        CHECK(read_zone("name = \"x\"\n", id, z).empty() == good);
    }
}

TEST_CASE("the areas' file: a row for each, with corners on the map and a name; anything else is refused")
{
    auto read = [](const std::string &text, std::vector<Area> &out) {
        TomlTable t;
        std::string err;

        REQUIRE(toml_parse(text, t, err));
        return areas_from_toml(t, MAPX, out, err);
    };
    std::vector<Area> areas, again;

    REQUIRE(read("areas = [[0, 0, 1023, 1023, \"All\", 3], [5, 5, 5, 5, \"x\", 0]]\n", areas));
    REQUIRE(areas.size() == 2);
    REQUIRE(read(areas_toml(areas), again));
    REQUIRE(again.size() == 2);
    CHECK(again[0].name == "All");
    CHECK(again[0].x2 == 1023);
    CHECK(again[1].x1 == 5);
    for (const char *text : {
                 "areas = [[5, 5, 4, 9, \"x\", 0]]\n",    /* corners the wrong way round */
                 "areas = [[0, 0, 1024, 9, \"x\", 0]]\n", /* off the map */
                 "areas = [[0, 0, 5, 9, \"\", 0]]\n",     /* no name */
                 "areas = [[0, 0, 5, 9, \"x\", 4]]\n",    /* how */
                 "areas = [[0, 0, 5, 9, \"x\"]]\n",       /* a value short */
                 "areas = 5\n",
                 "name = \"x\"\n",
         }) {
        INFO("the file ", text);
        CHECK_FALSE(read(text, again));
    }
}

/* the tests that read the shipped content: the content shake (tests/content_shake.py) leaves them out */
TEST_SUITE_BEGIN("content");

/* the text of all files under a folder, by name */
static std::map<std::string, std::string> texts_under(const fs::path &dir)
{
    std::map<std::string, std::string> out;

    for (const auto &e : fs::recursive_directory_iterator(dir)) {
        if (e.is_regular_file()) {
            out[fs::relative(e.path(), dir).string()] = read_file(e.path());
        }
    }
    return out;
}

TEST_CASE("content: dump then load changes nothing but what the game did to placed things, and dumps the same again")
{
    TempDir d;
    Cwd cwd(d.path);

    copy_world(d.path);
    auto before = dat_files(d.path);
    REQUIRE(dump() == 0);
    CHECK(fs::exists("content/char_templates"));
    CHECK(fs::exists(file_for("content/char_templates", "0364-grolm")));
    CHECK(fs::exists("content/map/00-00.toml"));
    const auto first = texts_under("content");
    REQUIRE(load() == 0);
    auto after = dat_files(d.path);
    for (size_t i = 0; i < before.size(); i++) {
        const std::string f = FILES[i];

        /* the street lights the guards had lit are out again, and with them the light on the map */
        if (f != "item.dat" && f != "map.dat") {
            INFO(f);
            CHECK(before[i] == after[i]);
        }
    }
    fs::remove_all("content");
    REQUIRE(dump() == 0);
    const auto second = texts_under("content");
    CHECK(first.size() > 14000);
    const bool same = first == second;
    CHECK(same);
}

TEST_CASE("content: every riddler has riddles and a place to send who solves one to, every row of switches its notes")
{
    Knowledge k;
    std::string err;

    for (const auto &e : fs::directory_iterator(source_dir() / "content" / "knowledge")) {
        TomlTable t;

        INFO(e.path().string());
        REQUIRE(toml_parse(read_file(e.path()), t, err));
        REQUIRE(read_knowledge_file(e.path().stem().string(), t, {}, k, err));
    }
    REQUIRE(finish_knowledge(k, err));
    CHECK(k.topic(KNOWN_BY_ALL));
    for (const Riddler &r : k.riddlers) {
        CHECK_FALSE(r.riddles.empty());
        CHECK(r.x * r.y > 0);
    }
    for (const auto &notes : k.notes) {
        CHECK(notes.size() >= SWITCHES_IN_ROW);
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
    /* the map's files have numbers of their own, which stay what the legend beside them says */
    fs::create_directories("content/map");
    fs::copy_file(committed / "map" / MAP_LEGEND_FILE, fs::path("content/map") / MAP_LEGEND_FILE);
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
        m += e.is_regular_file() && e.path().extension() == ".toml" /* not README.MD */ &&
             fs::relative(e.path(), committed).string().rfind(".studio-backup", 0) != 0;
    }
    CHECK(m == n);
}

TEST_SUITE_END();

/* ---- bringing content into a running server's world (the console's load-content) ---- */

namespace {

/* a small world with a server's life in it; files() writes the placed NPCs of the case */
struct RunningWorld : SmallWorld {
    static constexpr int TOM = 300, SAM = 301;

    RunningWorld()
    {
        write_file("content/npcs/0300-tom.toml", "temp = 100\nx = 40\ny = 40\nname = \"Tom\"\n");
        write_file("content/npcs/0301-sam.toml", "temp = 100\nx = 50\ny = 40\nname = \"Sam\"\n");
        REQUIRE(load() == 0);
        REQUIRE(storage().open());
        game().visibility.init();
        tick((int)seconds(12)); /* both have come */
    }
    ~RunningWorld()
    {
        storage().close();
    }
    static Character standing(int temp)
    {
        for (Character c : Character::all()) {
            if (c->temp == temp && c->used == USE_ACTIVE) {
                return c;
            }
        }
        return Character();
    }
};

} // namespace

TEST_CASE(
        "loading into a running world: an NPC that changed comes back changed, one without a file goes, the rest stay")
{
    RunningWorld w;
    const Character tom = w.standing(w.TOM), sam = w.standing(w.SAM);

    REQUIRE(tom);
    REQUIRE(sam);
    Character ann = make_player({.name = "Ann", .x = 45, .y = 45});
    sam->hp[ST_BARE] = 77;
    edit("content/npcs/0300-tom.toml", "\"Tom\"", "\"Thomas\"");
    CHECK(has(app().console.test_command("load-content"), "Loaded content: 1 templates changed or added"));
    CHECK_FALSE(w.standing(w.TOM));
    CHECK(w.standing(w.SAM) == sam);
    CHECK(sam->hp[ST_BARE] == 77); /* the same one, not another like it */
    CHECK(ann.used());
    CHECK(Tile::at(45, 45)->ch == (unsigned)ann.nr());
    tick((int)seconds(12));
    REQUIRE(w.standing(w.TOM));
    CHECK(std::string(w.standing(w.TOM)->name) == "Thomas");

    fs::remove("content/npcs/0301-sam.toml");
    CHECK(has(app().console.test_command("load-content"), "1 deleted"));
    tick((int)seconds(12));
    CHECK_FALSE(w.standing(w.SAM));
    CHECK(w.standing(w.TOM));
}

TEST_CASE("loading into a running world: who plays an NPC that changes is back in their own body")
{
    RunningWorld w;
    Speaker who({.name = "God", .flags = CF_GOD, .x = 45, .y = 45});
    const Character god = who.c;
    Character tom = w.standing(w.TOM);

    REQUIRE(tom);
    god_usurp(god, tom);
    REQUIRE(game().net.connection(who.ear.nr).usnr == tom.nr());
    edit("content/npcs/0300-tom.toml", "\"Tom\"", "\"Thomas\"");
    app().console.test_command("load-content");
    CHECK(game().net.connection(who.ear.nr).usnr == god.nr());
    CHECK_FALSE(god.has(CF_CCP));
}

TEST_CASE("loading into a running world: what a player dropped stays, also where a new thing takes its number or its "
          "tile")
{
    RunningWorld w;
    const Item on_tile = make_item({.name = "ring", .x = 60, .y = 60}),
               taken = make_item({.name = "cup", .x = 62, .y = 60}),
               apart = make_item({.name = "key", .x = 64, .y = 60});
    const int number = taken.nr();
    auto named = [](const char *name) {
        for (Item it : Item::all()) {
            if (it->used == USE_ACTIVE && !strcmp(it->name, name)) {
                return it;
            }
        }
        return Item();
    };
    char file[60];

    write_file("content/items/009000-sign.toml", "used = 1\nname = \"Sign\"\nx = 60\ny = 60\n");
    snprintf(file, sizeof(file), "content/items/%06d-stone.toml", number);
    write_file(file, "used = 1\nname = \"Stone\"\nx = 70\ny = 60\n");
    CHECK(has(app().console.test_command("load-content"), "2 placed items changed or added, 0 removed"));
    CHECK(Tile::at(60, 60).item() == named("Sign"));
    CHECK(std::string(Item(number)->name) == "Stone");
    CHECK(Tile::at(70, 60)->it == (unsigned)number);
    CHECK(Tile::at(64, 60).item() == apart);
    for (const char *name : {"ring", "cup", "key"}) {
        CAPTURE(name);
        const Item it = named(name);
        REQUIRE(it);
        CHECK(Tile::at(it->x, it->y).item() == it);
    }
    CHECK(named("ring") == on_tile);
    const bool aside = on_tile->x != 60 || on_tile->y != 60;
    CHECK(aside);
}

TEST_CASE("loading into a running world: a new wall is seen at once, and a file that is refused changes nothing")
{
    RunningWorld w;
    Character ann = make_player({.name = "Ann", .x = 45, .y = 45});

    for (int x = 41; x <= 49; x++) { /* (one alone is seen past) */
        write_file("content/items/0090" + std::to_string(x) + "-wall.toml",
                   "used = 1\nname = \"Wall\"\nx = " + std::to_string(x) +
                           "\ny = 46\nflags = " + std::to_string(IF_MOVEBLOCK | IF_SIGHTBLOCK) + "\n");
    }
    write_file("content/npcs/0300-tom.toml", "temp = 777\nx = 40\ny = 40\n");
    CHECK(has(app().console.test_command("load-content"), "there is no character template 777"));
    CHECK(Tile::at(45, 46)->it == 0u);
    CHECK(w.standing(w.TOM));

    write_file("content/npcs/0300-tom.toml", "temp = 100\nx = 40\ny = 40\nname = \"Tom\"\n");
    CHECK(game().visibility.can_see(ann, 45, 45, 45, 48, 10) != 0);
    const std::string said = app().console.test_command("load-content");
    CAPTURE(said);
    CHECK(has(said, "9 placed items changed or added"));
    CHECK(game().visibility.can_see(ann, 45, 45, 45, 48, 10) == 0);
}

TEST_CASE("loading into a running world: one number that can't be had, and nothing has moved to another")
{
    RunningWorld w;
    const Character ann = make_player({.name = "Ann", .x = 45, .y = 45});
    const Item carried = carry_item(ann, Carried::pack, 3, {.name = "cup"}),
               dropped = make_item({.name = "ring", .x = 60, .y = 60}), lost = make_item({.name = "key"});
    const auto place = [](Item it, int x) {
        char file[60];

        snprintf(file, sizeof(file), "content/items/%06d-stone.toml", it.nr());
        write_file(file, "used = 1\nname = \"Stone\"\nx = " + std::to_string(x) + "\ny = 70\n");
    };

    lost->x = lost->y = 0;
    place(carried, 70);
    place(dropped, 72);
    place(lost, 74);
    CHECK(has(app().console.test_command("load-content"),
              "item " + std::to_string(lost.nr()) + " is in use elsewhere"));
    CHECK(ann->item[3] == (unsigned)carried.nr());
    CHECK(std::string(carried->name) == "cup");
    CHECK(Tile::at(60, 60).item() == dropped);
    CHECK(std::string(dropped->name) == "ring");

    lost->used = USE_EMPTY;
    CHECK(has(app().console.test_command("load-content"), "3 placed items changed or added"));
    CHECK(ann->item[3] != (unsigned)carried.nr());
    CHECK(std::string(Item((int)ann->item[3])->name) == "cup");
    CHECK(std::string(Tile::at(60, 60).item()->name) == "ring");
    CHECK(std::string(carried->name) == "Stone");
}

TEST_CASE("loading into a running world: a quest that reads differently is sent again to who is on it")
{
    RunningWorld w;
    Speaker ann({.name = "Ann", .x = 45, .y = 45});
    const std::string rats = "title = \"Rats\"\ngiver = 300\noffer = [\"Kill them.\"]\ndone = [\"Thanks.\"]\n"
                             "objectives = [[\"kill\", \"Rats killed\", 8, \"kind\", 100]]\n";
    const auto log_entries = [&ann] {
        std::vector<merc_QuestLogEntry> out;

        sync_quests(ann.ear.c);
        for (const merc_Envelope &e : messages(ann.ear)) {
            if (e.which_body == merc_Envelope_quest_log_entry_tag) {
                out.push_back(e.body.quest_log_entry);
            }
        }
        return out;
    };

    write_file("content/quests/0007-rats.toml", rats);
    REQUIRE(has(app().console.test_command("load-content"), "; 1 quests changed"));
    game().quests->log.entry(ann.c, 7) = {.quest = 7, .underway = true, .counts = {5}};
    REQUIRE(log_entries().size() == 1);
    CHECK(log_entries().empty());

    app().console.test_command("load-content"); /* nothing is new */
    CHECK(log_entries().empty());

    edit("content/quests/0007-rats.toml", "\"Rats killed\"", "\"Rats and mice\"");
    app().console.test_command("load-content");
    const auto again = log_entries();
    REQUIRE(again.size() == 1);
    CHECK_FALSE(again[0].gone);
    CHECK(std::string(again[0].line[0].text) == "Rats and mice");
    CHECK(again[0].line[0].have == 5);

    fs::remove("content/quests/0007-rats.toml");
    app().console.test_command("load-content");
    const auto gone = log_entries();
    REQUIRE(gone.size() == 1);
    CHECK(gone[0].gone);
}

TEST_CASE("loading into a running world: the players' clients are told the sprites' names again if one has changed")
{
    RunningWorld w;
    Speaker ann({.name = "Ann", .x = 45, .y = 45});
    const auto told_with = [&ann](int sprite) {
        merc_Envelope e = merc_Envelope_init_zero;

        e.which_body = merc_Envelope_hand_tag;
        e.body.hand.sprite = (uint32_t)sprite;
        xsend_message(ann.ear.nr, e);
        const auto all = messages(ann.ear);
        return all.front().which_body == merc_Envelope_sprite_names_tag
                       ? std::string(all.front().body.sprite_names.sprite[0].name)
                       : "";
    };

    for (const char *name : {"ground/plain", "characters/plain/stand/down.1", "items/pear"}) {
        write_file(new_sprite("sprites", name), "");
    }
    app().console.test_command("load-content");
    const int pear = game().sprites.number("items/pear");
    REQUIRE(pear);
    CHECK(told_with(pear) == "items/pear");
    app().console.test_command("load-content"); /* nothing is new */
    CHECK(told_with(pear) == "");

    fs::rename("sprites/items/pear.png", "sprites/items/plum.png");
    REQUIRE(has(app().console.test_command("load-content"), "; 2 sprites changed")); /* one is gone, one is new */
    CHECK(told_with(game().sprites.number("items/plum")) == "items/plum");
}

TEST_CASE("loading into a running world: whoever is at a riddle has to begin again when the riddles are others")
{
    RunningWorld w;
    Character ann = make_player({.name = "Ann", .x = 45, .y = 45}),
              riddler = make_npc({.name = "Riddler", .x = 46, .y = 45});

    riddler->npc.know_area = RIDDLER_FIRST;
    game().knowledge.riddlers[0].riddles = {{{"What?"}, {"that"}}, {{"Who?"}, {"me"}}};
    game().riddles.pose(riddler, ann);
    REQUIRE(game().riddles.guesser(riddler) == ann);
    REQUIRE(has(app().console.test_command("load-content"),
                "1 knowledge files changed")); /* the files have no riddle */
    CHECK_FALSE(game().riddles.guesser(riddler));
    CHECK_FALSE(game().riddles.hear(ann, "that"));
}
