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
    REQUIRE(ed.history.dirty_chunks() == 1);
    int written = 0;

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK(written == 1);
    CHECK_FALSE(ed.history.dirty());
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

    REQUIRE(ed.history.save(s.dir.string(), err, written));
    REQUIRE(fs::exists(s.dir / "map" / "00-00.toml"));
    ed.brush.sprite = 0;
    ed.paint_rect(0, 0, 1, 0);
    REQUIRE(ed.history.save(s.dir.string(), err, written));
    CHECK_FALSE(fs::exists(s.dir / "map" / "00-00.toml"));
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
