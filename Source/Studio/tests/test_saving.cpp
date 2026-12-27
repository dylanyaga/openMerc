/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* What a save writes, and its backups. */
#include "village.h"

TEST_CASE("saving writes only the changed chunks, and loading them again gives the edit")
{
    Scratch s("studio-test-save");
    MapData map;
    std::string err;

    village(map);
    for (int x = 0; x < 2 * CHUNK; x++) { /* two chunk files */
        map.tiles[(size_t)x].sprite = 7;
    }
    MapWriter numbers;
    REQUIRE(map_numbers(map, plain_ids(), numbers, err));
    s.legend(numbers.legend());
    map.legend = numbers.legend();
    for (int c : {0, 1}) {
        bool empty;

        s.write(("map/" + chunk_file_name(c, 0)).c_str(), chunk_text(map, numbers, c, 0, empty));
    }
    const std::string first = slurp(s.dir / "map" / "00-00.toml"), before = slurp(s.dir / "map" / "01-00.toml");
    Editor ed(map);

    ed.brush.layer = Layer::Flags;
    ed.brush.flag_bit = 8;
    ed.paint_rect(3, 4, 5, 4);
    REQUIRE(ed.history.dirty_chunks() == 1);
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK(written == 1);
    CHECK_FALSE(ed.history.dirty());
    CHECK(slurp(s.dir / "map" / "01-00.toml") == before); /* untouched */
    CHECK(slurp(s.dir / "map" / "00-00.toml") != first);
    CHECK_FALSE(fs::exists(s.dir / "map" / "00-00.toml.tmp"));
    MapData again;

    REQUIRE(again.load(s.dir.string(), plain_ids(), err));
    CHECK(again.at(3, 4).flags == (map.at(3, 4).flags));
    CHECK((again.at(5, 4).flags >> 8 & 1) == 1);
    CHECK((again.at(6, 4).flags >> 8 & 1) == (map.at(6, 4).flags >> 8 & 1));
}

TEST_CASE("the numbers in the map's files are their own: a save keeps them and gives a new sprite one that is free")
{
    Scratch s("studio-test-legend");
    MapData map, again;
    std::string err;
    int written = 0;

    /* 5 is the ground here, which the names call 11 */
    s.write("map/00-00.toml", layer("sprite", 5) + layer("fsprite", 0) + layer("flags", 0));
    s.write("map/01-00.toml", layer("sprite", 5) + layer("fsprite", 0) + layer("flags", 0));
    s.legend({{5, "things/s11"}});
    const std::string other = slurp(s.dir / "map" / "01-00.toml");
    REQUIRE_MESSAGE(map.load(s.dir.string(), plain_ids(), err), err);
    CHECK(map.at(3, 4).sprite == 11);

    Editor ed(map);
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 5; /* a number that is another's in the files */
    ed.paint_rect(3, 4, 3, 4);
    ed.brush.sprite = 40;
    ed.paint_rect(4, 4, 4, 4);
    REQUIRE_MESSAGE(ed.history.save(s.dir.string(), plain_ids(), err, written), err);
    CHECK(written == 1); /* the legend is not told */
    CHECK(map.legend == MapLegend{{1, "things/s5"}, {5, "things/s11"}, {40, "things/s40"}});
    CHECK(slurp(s.dir / "map" / MAP_LEGEND_FILE) == legend_toml(map.legend));
    CHECK(slurp(s.dir / "map" / "01-00.toml") == other);
    REQUIRE_MESSAGE(again.load(s.dir.string(), plain_ids(), err), err);
    CHECK(again.at(3, 4).sprite == 5);
    CHECK(again.at(4, 4).sprite == 40);
    CHECK(again.at(5, 4).sprite == 11);
    CHECK(again.at(40, 4).sprite == 11);
}

TEST_CASE("a sprite without a name cannot be saved, and nothing else is then")
{
    Scratch s("studio-test-nameless");
    MapData map;
    std::string err;
    int written = 0;
    const SpriteIds few{[](int n) { return n < 100 ? "things/s" + std::to_string(n) : std::string(); },
                        plain_ids().number};

    village_template(map, 900, "name = \"Shield\"\nsprite = [7, 0]\n");
    Editor ed(map);
    ed.brush.layer = Layer::Floor;
    ed.brush.sprite = 5;
    ed.paint_rect(1, 0, 1, 0);
    TomlTable t = map.item_templates[0].table;
    table_set(t, "sprite_override", int_value(100));
    REQUIRE_MESSAGE(ed.replace_item_template(0, t, err), err);
    CHECK_FALSE(ed.history.save(s.dir.string(), few, err, written));
    CHECK(err == "Item kind 900 (Shield): sprite_override: sprite 100 has no name");
    CHECK(ed.history.dirty());
    CHECK(fs::is_empty(s.dir / "map"));

    ed.history.undo();
    ed.brush.sprite = 100;
    ed.paint_rect(1, 0, 1, 0);
    CHECK_FALSE(ed.history.save(s.dir.string(), few, err, written));
    CHECK(err == "sprite 100 on the map has no name");
}

TEST_CASE("a backup that names a sprite which is gone is not put back")
{
    Scratch s("studio-test-old-backup");
    std::string err, what;
    const auto fits = [](const std::string &file, std::string &why) {
        return names_known_sprites(file, plain_ids(), why);
    };
    const auto save = [&](const char *file, const std::string &old_text) {
        fs::create_directories((s.dir / file).parent_path());
        s.write(file, old_text);
        REQUIRE(apply_file_ops(s.dir, {{s.dir / file, false, "now"}}, err));
    };

    for (const auto &[file, good, bad] : std::vector<std::array<std::string, 3>>{
                 {"item_templates/0001-a.toml", "sprite = [\"things/s4\", \"\"]\n",
                  "sprite = [\"things/gone\", \"\"]\n"},
                 {"items/000001-a.toml", "sprite = [\"things/s4\", \"\"]\n", "sprite = [4, 0]\n"},
                 {"npcs/0001-a.toml", "temp = 3\n", "sprite = \"things/gone\"\n"},
                 {"char_templates/0001-a.toml", "sprite = \"things/s4\"\n", "sprite = 2000\n"},
                 {"map/legend.toml", "4 = \"things/s4\"\n", "4 = \"things/gone\"\n"}}) {
        CAPTURE(file);
        save(file.c_str(), bad);
        CHECK_FALSE(restore_last_backup(s.dir, fits, what, err));
        CHECK(err.find(file) != std::string::npos);
        CHECK(slurp(s.dir / file) == "now");
        fs::remove_all(s.dir / ".studio-backup");
        save(file.c_str(), good);
        CHECK(restore_last_backup(s.dir, fits, what, err));
        CHECK(slurp(s.dir / file) == good);
    }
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

    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    REQUIRE(fs::exists(s.dir / "map" / "00-00.toml"));
    ed.brush.sprite = 0;
    ed.paint_rect(0, 0, 1, 0);
    REQUIRE(ed.history.save(s.dir.string(), plain_ids(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "map" / "00-00.toml"));
}

TEST_CASE("a save backs up what it changes and the last save can be undone")
{
    Scratch s("studio_backup_test");
    std::string err, what;
    const auto always = [](const std::string &, std::string &) {
        return true;
    };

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

    REQUIRE(restore_last_backup(s.dir, always, what, err));
    CHECK(slurp(s.dir / "a.toml") == "old a");
    CHECK(slurp(s.dir / "b.toml") == "old b");
    CHECK_FALSE(fs::exists(s.dir / "sub" / "c.toml")); /* made by that save */
    CHECK(backup_count(s.dir) == 0);
    CHECK_FALSE(restore_last_backup(s.dir, always, what, err));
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
