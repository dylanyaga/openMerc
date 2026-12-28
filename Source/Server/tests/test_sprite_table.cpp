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
 * What the world calls its sprites (game/world/sprite_table.h), and how it learns the names with its content.
 */
#include "testutil.h"

#include "core/server.h"
#include "app/app.h"
#include "game/world/sprite_table.h"
#include "storage/content_files.h"
#include "storage/db/sprites_db.h"

#include "new_db.h"

TEST_CASE("sprite table: each number has a name and each name a number")
{
    SpriteTable t;

    CHECK(t.add(7, "items/sword"));
    CHECK(t.add(65535, "items/bow"));
    CHECK(t.name(7) == "items/sword");
    CHECK(t.number("items/sword") == 7);
    CHECK(t.name(8).empty());
    CHECK(t.number("items/axe") == 0);
    CHECK_FALSE(t.add(7, "items/axe"));
    CHECK_FALSE(t.add(8, "items/sword"));
    CHECK_FALSE(t.add(0, "items/axe"));
    CHECK_FALSE(t.add(65536, "items/axe"));
    CHECK_FALSE(t.add(8, ""));
    CHECK(t.names() == std::map<int, std::string>{{7, "items/sword"}, {65535, "items/bow"}});
}

TEST_CASE("sprite table: a picture is followed by the next of its own row, whatever number that has")
{
    SpriteTable t;

    t.add(50, "items/sword.1");
    t.add(20, "items/sword.2");
    t.add(30, "items/sword.3");
    t.add(31, "items/ring");
    t.add(32, "things/lamp.lit.1");
    t.add(33, "things/lamp.lit.2");
    t.add(34, "things/lamp.out");
    t.add(35, "items/gem.9");
    t.add(36, "items/gem.10");
    CHECK(t.next(50) == 20);
    CHECK(t.next(20) == 30);
    CHECK(t.next(30) == 30); /* the last, though 31 is a ring */
    CHECK(t.next(31) == 31);
    CHECK(t.next(32) == 33);
    CHECK(t.next(33) == 33);
    CHECK(t.next(34) == 34);
    CHECK(t.next(35) == 36);
    CHECK(t.next(99) == 99); /* it knows none */
    CHECK(t.next(0) == 0);

    CHECK(t.in_row(50, 0) == 50);
    CHECK(t.in_row(30, 0) == 50);
    CHECK(t.in_row(20, 2) == 30);
    CHECK(t.in_row(50, 7) == 30);
    CHECK(t.in_row(33, 0) == 32);
    CHECK(t.in_row(31, 2) == 31);
    CHECK(t.in_row(99, 2) == 99);
}

TEST_CASE("sprite table: world.db keeps it")
{
    TempDir d;
    Cwd cwd(d.path);
    TestDb t;
    SpriteTable kept, read;
    size_t rows = 0;

    CHECK(sprites_table(read).load_all(t.db, &rows) == 0); /* none yet */
    kept.add(9, "items/sword.1");
    kept.add(4, "items/sword.2");
    REQUIRE(sprites_table(kept).save_all(t.db));
    CHECK(sprites_table(read).load_all(t.db, &rows) == 1);
    CHECK(rows == 2);
    CHECK(read == kept);
    kept.add(5, "items/ring");
    REQUIRE(sprites_table(kept).save_all(t.db)); /* instead of what was there */
    CHECK(sprites_table(read).load_all(t.db, &rows) == 1);
    CHECK(read == kept);
}

TEST_CASE("the sprites that go with a folder of content: server.conf's, those beside it, or the source tree's")
{
    TempDir d;
    Cwd cwd(d.path);
    const fs::path here = fs::canonical(d.path);

    fs::create_directories("tree/Source/Server/content");
    CHECK(sprites_folder("tree/Source/Server/content").empty());
    fs::create_directories("tree/Resources/Sprites");
    CHECK(fs::canonical(sprites_folder("tree/Source/Server/content")) == here / "tree/Resources/Sprites");
    fs::create_directories("tree/Source/Server/sprites");
    CHECK(fs::canonical(sprites_folder("tree/Source/Server/content")) == here / "tree/Source/Server/sprites");
    write_file("server.conf", "sprites = /somewhere/else\n");
    REQUIRE(app().config.load("server.conf") == 0);
    CHECK(sprites_folder("tree/Source/Server/content") == "/somewhere/else");
    write_file("server.conf", "sprites =\n");
    REQUIRE(app().config.load("server.conf") == 0); /* for the cases after this one */
    CHECK(fs::canonical(sprites_folder("tree/Source/Server/content")) == here / "tree/Source/Server/sprites");
}

TEST_CASE("sprite table: a folder's sprites, by the alphabet")
{
    SpriteTable t;

    t.add(5, "characters/skeleton");
    t.add(6, "characters/grolm");
    t.add(4, "items/ring");
    CHECK(t.in_folder("characters/") == std::vector<std::string>{"grolm", "skeleton"});
    CHECK(t.in_folder("ground/").empty());
}

TEST_CASE("sprite table: the pictures the code names are found by it, and none in a world that knows none")
{
    SpriteTable t;

    CHECK(t.number(Picture::bless) == 0);
    CHECK_FALSE(t.is(0, Picture::bless));
    t.add(70, "icons/bless");
    CHECK(t.number(Picture::bless) == 70);
    CHECK(t.is(70, Picture::bless));
    CHECK_FALSE(t.is(71, Picture::bless));
}

TEST_CASE("sprite table: a picture keeps its number when others come and go, and a new one gets none that another had")
{
    SpriteTable t;

    REQUIRE(t.take({"characters/ape", "items/ring", "things/lamp"}));
    CHECK(t.names() == std::map<int, std::string>{{1, "characters/ape"}, {2, "items/ring"}, {3, "things/lamp"}});
    REQUIRE(t.take({"characters/ape", "characters/imp", "items/axe", "things/lamp"}));
    CHECK(t.names() == std::map<int, std::string>{
                               {1, "characters/ape"}, {3, "things/lamp"}, {4, "characters/imp"}, {5, "items/axe"}});
    REQUIRE(t.take({"items/axe"}));
    CHECK(t.names() == std::map<int, std::string>{{5, "items/axe"}});
}

TEST_CASE("sprite table: when the last number is given, those that are free are, and what does not fit is refused")
{
    SpriteTable t;
    std::vector<std::string> all;

    t.add(65534, "items/ring");
    t.add(1, "items/axe");
    REQUIRE(t.take({"items/axe", "items/bow", "items/gem", "items/ring"}));
    CHECK(t.names() ==
          std::map<int, std::string>{{1, "items/axe"}, {2, "items/gem"}, {65534, "items/ring"}, {65535, "items/bow"}});

    for (int n = 1; n <= 65535; n++) {
        all.push_back("items/i" + std::to_string(n));
    }
    REQUIRE(t.take(all));
    CHECK(t.names().size() == 65535);
    all.push_back("items/one_too_many");
    CHECK_FALSE(t.take(all));
    CHECK(t.names().size() == 65535); /* it has what it had */
}

TEST_SUITE_BEGIN("content");

TEST_CASE("the pictures the code names are in the folder of sprites")
{
    SpriteBook folder;
    std::string err;

    REQUIRE_MESSAGE(folder.load((source_dir() / "../../Resources/Sprites").string(), err), err);
    for (const char *name : PICTURE_NAMES) {
        INFO(name);
        CHECK(folder.find(name) >= 0);
    }
    for (const char *name : WINDOW_PICTURES) { /* the client's own */
        INFO(name);
        CHECK(folder.find(name) >= 0);
    }
    for (const char *name : STUDIO_PICTURES) {
        INFO(name);
        CHECK(folder.find(name) >= 0);
    }
}

TEST_SUITE_END();
