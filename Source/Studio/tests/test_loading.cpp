/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Reading the content, and writing every record back as it was. */
#include "world/chunk_writer.h"
#include "village.h"
#include "Common/placed_item.h"

TEST_CASE("the game's content loads whole, and nothing in it can be picked up")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    CHECK(map.chunk_files == 1024);
    CHECK_FALSE(map.items.empty());
    CHECK_FALSE(map.item_templates.empty());
    CHECK_FALSE(map.npcs.empty());
    /* the content holds nothing that can be picked up: what lies about in a world is not dumped into it */
    CHECK(map.loose_items == 0);
    for (const PlacedItem &it : map.items) {
        CHECK((table_int(it.table, "flags") & IF_TAKE) == 0);
    }
    CHECK_FALSE(map.zones.empty());
    CHECK(map.areas_from_file);
    CHECK_FALSE(map.areas.empty());
    CHECK_FALSE(map.recipes.potion.rows.empty());
}

TEST_CASE("an item that can be picked up is not loaded, and its number stays taken")
{
    Scratch s("studio-test-loose-item");

    fs::create_directories(s.dir / "items");
    s.write("items/000007-loot.toml", "used = 1\nflags = " + std::to_string(IF_TAKE) + "\nx = 3\ny = 4\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), plain_ids(), err));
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

    CHECK_FALSE(map.load(s.dir.string(), plain_ids(), err));
    CHECK(err.find("00-00.toml") != std::string::npos);
    CHECK(err.find("sprite: expected 32 rows of 32 numbers") != std::string::npos);
}

TEST_CASE("a chunk with too few rows is refused")
{
    Scratch s("studio-test-few-rows");

    s.write("map/03-02.toml", layer("sprite", 7, 31, 32));
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), plain_ids(), err));
    CHECK(err.find("03-02.toml") != std::string::npos);
}

TEST_CASE("a chunk's layers land on the right tiles and a missing zone stays empty")
{
    Scratch s("studio-test-layers");

    s.write("map/02-01.toml", layer("sprite", 11) + layer("fsprite", 0) + layer("flags", 5));
    s.legend({{11, "things/s11"}});
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), plain_ids(), err));
    CHECK(map.at(2 * 32, 32).sprite == 11);
    CHECK(map.at(2 * 32 + 31, 32 + 31).flags == 5);
    CHECK(map.at(2 * 32 + 31, 32 + 31).fsprite == 0);
    CHECK(map.at(0, 0).sprite == 0); /* no file: empty */
    CHECK(map.at(3 * 32, 32).sprite == 0);
}

TEST_CASE("decorations and shifted items are read from their lists and written back the same")
{
    Scratch s("studio-test-decor");
    const std::string lists = "decor = [\n  [31, 2, 16554, -16, 8],\n]\n";

    s.write("map/02-01.toml",
            layer("sprite", 11) + layer("fsprite", 0) + layer("flags", 5) + lists + "item_shift = [[4, 3, 0, -20]]\n");
    s.legend({{11, "things/s11"}, {16554, "things/s16554"}});
    MapData map;
    MapWriter numbers;
    std::string err;
    bool empty = true;

    REQUIRE(map.load(s.dir.string(), plain_ids(), err));
    const Tile &hung = map.at(2 * 32 + 31, 32 + 2), &table = map.at(2 * 32 + 4, 32 + 3);
    CHECK(hung.decor == 16554);
    CHECK(hung.decor_x == -16);
    CHECK(hung.decor_y == 8);
    CHECK(hung.item_y == 0);
    CHECK(table.item_y == -20);
    CHECK(table.decor == 0);
    REQUIRE(map_numbers(map, plain_ids(), numbers, err));
    const std::string text = chunk_text(map, numbers, 2, 1, empty);
    CHECK_FALSE(empty);
    CHECK(text.find(lists) != std::string::npos);
    CHECK(text.find("item_shift = [\n  [4, 3, 0, -20],\n]\n") != std::string::npos);
}

TEST_CASE("content with a sprite that is not there is refused with the file and the line")
{
    Scratch s("studio-test-no-sprite");
    MapData map;
    std::string err;
    const auto refused = [&](const std::string &file, const std::string &text, const std::string &why) {
        fs::create_directories((s.dir / file).parent_path());
        s.write(file.c_str(), text);
        CHECK_FALSE(map.load(s.dir.string(), plain_ids(), err));
        CHECK(err == (s.dir / file).string() + ": " + why);
        fs::remove(s.dir / file);
    };

    refused("item_templates/0001-a.toml", "used = 1\nsprite = [\"\",\n  \"things/gone\"]\n",
            "line 3: sprite: there is no sprite things/gone");
    refused("char_templates/0001-a.toml", "used = 1\nsprite = 2000\n", "line 2: sprite: expected the name of a sprite");
    refused("map/legend.toml", "4 = \"things/gone\"\n", "4: there is no sprite things/gone");
    refused("map/00-00.toml", layer("sprite", 7) + layer("fsprite", 0) + layer("flags", 0),
            "sprite: legend.toml has no line for 7");
    CHECK(map.load(s.dir.string(), plain_ids(), err));
}

TEST_CASE("a file that is not a chunk name is refused")
{
    Scratch s("studio-test-bad-name");

    s.write("map/abc.toml", "");
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), plain_ids(), err));
    CHECK(err.find("abc.toml") != std::string::npos);
}

TEST_CASE("a folder that is not content is refused")
{
    MapData map;
    std::string err;

    CHECK_FALSE(map.load("/nonexistent-studio-test-folder", plain_ids(), err));
    CHECK(err.find("map") != std::string::npos);
}

TEST_CASE("an item off the map is refused")
{
    Scratch s("studio-test-item-off");

    fs::create_directories(s.dir / "items");
    s.write("items/000001-lost.toml", "name = \"Lost\"\nx = 5000\ny = 3\nsprite = [\"things/s4\", \"\"]\n");
    MapData map;
    std::string err;

    CHECK_FALSE(map.load(s.dir.string(), plain_ids(), err));
    CHECK(err.find("000001-lost.toml") != std::string::npos);
}

TEST_CASE("items on one tile are chained in file order")
{
    Scratch s("studio-test-item-chain");

    fs::create_directories(s.dir / "items");
    s.write("items/000001-a.toml", "name = \"A\"\nx = 5\ny = 3\nsprite = [\"things/s4\", \"\"]\n");
    s.write("items/000002-b.toml", "name = \"B\"\nx = 5\ny = 3\nsprite = [\"things/s6\", \"\"]\n");
    MapData map;
    std::string err;

    REQUIRE(map.load(s.dir.string(), plain_ids(), err));
    const int first = map.item_at(5, 3);

    REQUIRE(first >= 0);
    CHECK(map.items[(size_t)first].name == "A");
    REQUIRE(map.items[(size_t)first].next >= 0);
    CHECK(map.items[(size_t)map.items[(size_t)first].next].name == "B");
    CHECK(map.items[(size_t)map.items[(size_t)first].next].next == -1);
}

TEST_CASE("every chunk is written back byte for byte as the server wrote it")
{
    MapData map;
    std::string err;

    MapWriter numbers;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    REQUIRE(map_numbers(map, real_ids(), numbers, err));
    CHECK(legend_toml(numbers.legend()) == slurp(fs::path(CONTENT) / "map" / MAP_LEGEND_FILE));
    int checked = 0;

    for (int cy = 0; cy < 32; cy++) {
        for (int cx = 0; cx < 32; cx++) {
            char name[32];
            bool empty;

            snprintf(name, sizeof(name), "%02d-%02d.toml", cx, cy);
            const std::string text = chunk_text(map, numbers, cx, cy, empty);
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

TEST_CASE("every item, NPC and template file is written back byte for byte")
{
    for (const std::string folder : {"items", "item_templates", "char_templates", "npcs"}) {
        const bool placed = folder == "items" || folder == "npcs"; /* kind, place and own values (zeros too) */
        int n = 0;

        for (const auto &e : fs::directory_iterator(fs::path(CONTENT) / folder)) {
            RecordFile rec;
            std::string err;

            REQUIRE(read_record(e.path().string(), rec, err));
            const std::string text = placed ? placed_toml(rec.comment, rec.table) : record_text(rec);

            if (text != slurp(e.path())) {
                FAIL_CHECK(e.path().string() << " is not written back as it was");
            }
            n++;
        }
        CHECK(n > 200);
    }
}

TEST_CASE("the shared field lists know every key of every record file, in the files' order")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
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

TEST_CASE("the NPCs are the characters that have a place and respawn there; each is found under its tile")
{
    MapData map;

    village(map);
    const int n = map.npc_at[(size_t)549 + (size_t)500 * MAP_SIZE];

    REQUIRE(n >= 0);
    CHECK(map.npcs[(size_t)n].name == "Geoffrey");
    CHECK(map.npcs[(size_t)n].on_map());
    for (const Npc &c : map.npcs) {
        CHECK(c.on_map() == (c.number < 100)); /* the golems are only templates */
    }
    CHECK(idle_sprite_offset(3) == 0);  /* up */
    CHECK(idle_sprite_offset(4) == 8);  /* down */
    CHECK(idle_sprite_offset(1) == 24); /* right */
}

TEST_CASE("every NPC's file name follows its number and name")
{
    MapData map;
    std::string err;

    REQUIRE(map.load(CONTENT, real_ids(), err));
    for (const Npc &n : map.npcs) {
        char num[16];

        snprintf(num, sizeof(num), "%04d-", n.number);
        INFO(n.file);
        CHECK(n.file == (n.kind() ? "npcs/" : "char_templates/") + std::string(num) + record_slug(n.name) + ".toml");
    }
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
    CHECK(record_error("name = \"" + std::string(40, 'a') + "\"\n", c, nc) ==
          "name: expected a string of at most 39 bytes");
    CHECK(record_error("alpha = 255\n", c, nc) == "");
    CHECK(record_error("alpha = 256\n", c, nc) == "alpha: 256 does not fit");
    CHECK(record_error("alignment = -32769\n", c, nc) == "alignment: -32769 does not fit");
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
    CHECK(err == "only sprite, fsprite, flags, zone, decor and item_shift");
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

    REQUIRE(map.load(CONTENT, real_ids(), err));
    CHECK(map.recipes.potion.rows.size() > 0);
    CHECK(map.recipes.soulstone_equipment.size() > 0);

    std::map<int, std::string> names;
    for (const auto &t : map.item_templates) {
        names[t.number] = t.name;
    }
    const RecipeTemplates temps{MAXTITEM, [](int) { return true; },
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

TEST_CASE("toml: arrays nested past the limit are refused, not followed until the stack ends")
{
    TomlTable t;
    std::string err;

    CHECK(toml_parse("x = " + std::string(32, '[') + std::string(32, ']') + "\ny = [[1], [2]]", t, err));
    CHECK_FALSE(toml_parse("x = " + std::string(33, '[') + std::string(33, ']'), t, err));
    CHECK(err.find("nested") != std::string::npos);
    CHECK_FALSE(toml_parse("x = " + std::string(1000000, '['), t, err));
}
