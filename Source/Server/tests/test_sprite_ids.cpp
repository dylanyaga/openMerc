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
 * The way between the sprites' names in the content files and a program's numbers (Common/sprite_ids.h).
 */
#include "doctest.h"

#include <string>

#include "Common/sprite_ids.h"

namespace {

/* 1 to 99 are a, aa, aaa, ... */
const SpriteIds LETTERS{[](int n) { return n < 100 ? std::string((size_t)n, 'a') : std::string(); },
                        [](const std::string &name) { return (int)name.size(); }};

constexpr RecordField FIELDS[] = {{"name", Kind::str, Elem::i8, 40, 0},
                                  {"sprite", Kind::arr, Elem::sprite, 2, 0},
                                  {"look", Kind::num, Elem::sprite, 1, 0},
                                  {"value", Kind::num, Elem::u16, 1, 0}};

TomlTable table(const std::string &text)
{
    TomlTable t;
    std::string err;

    REQUIRE_MESSAGE(toml_parse(text, t, err), err);
    return t;
}

ChunkTile tile(unsigned long long sprite, unsigned long long fsprite, int decor)
{
    ChunkTile t;

    t.sprite = sprite;
    t.fsprite = fsprite;
    t.decor = decor;
    t.flags = t.zone = 7;
    return t;
}

} // namespace

TEST_CASE("sprites by name: only a record's sprites change, both ways")
{
    TomlTable t = table("name = \"aaa\"\nsprite = [3, 0]\nlook = 1\nvalue = 3\n");
    std::string err;

    CHECK(sprites_to_names(t, FIELDS, std::size(FIELDS), LETTERS, err));
    const std::string text = record_toml("", t);
    CHECK(text == "name                = \"aaa\"\nsprite              = [\"aaa\", \"\"]\n"
                  "look                = \"a\"\nvalue               = 3\n");
    TomlTable back = table(text);
    REQUIRE_MESSAGE(sprites_to_numbers(back, FIELDS, std::size(FIELDS), LETTERS, err), err);
    CHECK(record_toml("", back) == "name                = \"aaa\"\nsprite              = [3, 0]\n"
                                   "look                = 1\nvalue               = 3\n");
}

TEST_CASE("sprites by name: a number without a name is said and stays; the others are named")
{
    TomlTable t = table("sprite = [100, 2]\nlook = 200\nvalue = 100\n");
    std::string err;

    CHECK_FALSE(sprites_to_names(t, FIELDS, std::size(FIELDS), LETTERS, err));
    CHECK(err == "sprite: sprite 100 has no name");
    CHECK(toml_find(t, "sprite")->array[0].integer == 100);
    CHECK(toml_find(t, "sprite")->array[1].string == "aa");
    CHECK(toml_find(t, "look")->integer == 200);
}

TEST_CASE("sprites by name: a sprite in a sprite's text is renamed, and no other text")
{
    const auto lamp = [](const std::string &text) {
        return rename_in_text(text, "things/lamp", "x/y");
    };

    CHECK(lamp("a = [\"things/lamp\", \"things/lamp.lit.2\"]") == "a = [\"x/y\", \"x/y.lit.2\"]");
    CHECK(lamp("a = \"things/lamps\"") == "a = \"things/lamps\"");
    CHECK(lamp("a = \"things/lamp_post\"") == "a = \"things/lamp_post\"");
    CHECK(lamp("a = \"my things/lamp\"") == "a = \"my things/lamp\"");
    CHECK(lamp("a = \"the \\\"things/lamp\\\"\"") == "a = \"the \\\"things/lamp\\\"\"");
    CHECK(lamp("\"things/lamp") == "\"things/lamp"); /* the text ends */
    CHECK(lamp("").empty());
}

TEST_CASE("the map's numbers: a sprite keeps the one it has in the files, a new one has its own or the lowest free one")
{
    const MapLegend was = {{2, "aaaa"}, {4, "a"}, {9, "gone"}};
    MapWriter out;
    std::string err;

    /* 4 is called 2 and 1 is called 4 there; 2 finds its number taken, 3 does not */
    REQUIRE_MESSAGE(out.use({1, 2, 3, 4}, was, LETTERS, err), err);
    CHECK(out.legend() == MapLegend{{1, "aa"}, {2, "aaaa"}, {3, "aaa"}, {4, "a"}});
    const ChunkTile t = out.translate(tile(4, 1, 2));
    CHECK(t.sprite == 2);
    CHECK(t.fsprite == 4);
    CHECK(t.decor == 1);
    CHECK(t.flags == 7);
    CHECK(t.zone == 7);
    CHECK(out.translate(tile(0, 0, 0)).sprite == 0);

    MapReader in;
    std::vector<ChunkTile> tiles = {t, tile(0, 0, 0)};
    REQUIRE_MESSAGE(in.use(out.legend(), LETTERS, err), err);
    REQUIRE_MESSAGE(in.translate(tiles, err), err);
    CHECK(tiles[0].sprite == 4);
    CHECK(tiles[0].fsprite == 1);
    CHECK(tiles[0].decor == 2);
    CHECK(tiles[1].sprite == 0);

    for (const auto &[bad, layer] :
         {std::pair{tile(5, 0, 0), "sprite"}, {tile(0, 70000, 0), "fsprite"}, {tile(0, 0, 9), "decor"}}) {
        tiles = {bad};
        CHECK_FALSE(in.translate(tiles, err));
        CHECK(err.starts_with(std::string(layer) + ": legend.toml has no line for "));
    }
    CHECK_FALSE(out.use({100}, was, LETTERS, err));
    CHECK(err == "sprite 100 on the map has no name");
}

TEST_CASE("the map's legend: a line for each number, and a name has one")
{
    const MapLegend legend = {{1, "ground/grass.1"}, {65535, "things/lamp"}};
    MapLegend read;
    std::string err;

    REQUIRE_MESSAGE(legend_from_toml(table(legend_toml(legend)), read, err), err);
    CHECK(read == legend);
    for (const char *bad : {"0 = \"a\"", "65536 = \"a\"", "x = \"a\"", "1 = 2", "1 = \"\"", "1 = \"a\"\n2 = \"a\"",
                            "1 = \"a\"\n01 = \"b\""}) {
        CAPTURE(bad);
        CHECK_FALSE(legend_from_toml(table(bad), read, err));
        CHECK(err.starts_with("line "));
    }
}
