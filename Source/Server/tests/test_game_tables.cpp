/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The small tables of the game as files (Common/game_tables.h): written and read again, and what is refused. */

#include "core/server.h"
#include "doctest.h"

#include <string>

#include "Common/game_tables.h"
#include "Common/skill_table.h"

namespace {

GameTables some_tables()
{
    GameTables t;

    t.treasures = {{500, {20}, {20, 21, 20}}, {-1, {22}, {23}}};
    t.stone_piles = {{20}, {21, 22}};
    t.crystal_finds = {{30, 0, {24}}, {200, 40, {24, 25}}};
    t.armor = {{40, {30, 31, 32, 33, 34, 35}}};
    t.weapons = {{SK_SWORD, 12, 13, 14, 36}};
    t.rare_weapons = {{36, {41, 42, 43, 44}}};
    t.special_armor = {{57, "items/helmet_godly.1"}, {59, "items/armor_godly"}};
    t.labyrinth = {{50, 60, 7}, {70, 80, 0}};
    t.soulstone_changes = {{50, 51, 10, 20}};
    t.soulstone_skills = {SK_SWORD, SK_BLESS};
    return t;
}

/* items 1 to 99, characters 1 to 9 and the sprites in items/ are there */
const TableNames names{[](int n) { return n > 0 && n < 100; }, [](int n) { return n > 0 && n < 10; },
                       [](int n) { return "Item " + std::to_string(n); },
                       [](int n) { return "Npc " + std::to_string(n); },
                       [](const std::string &s) { return s.starts_with("items/"); }};

/* why a file with this text is refused; empty when it is not */
std::string refused(const char *file, const std::string &text)
{
    TomlTable t;
    GameTables out;
    std::string err;

    REQUIRE_MESSAGE(toml_parse(text, t, err), err);
    return read_table_file(file, t, names, out, err) ? "" : err;
}

} // namespace

TEST_CASE("game tables: what is written is read again, all of it")
{
    const GameTables tables = some_tables();
    GameTables again;

    for (const auto &[file, text] : table_files(tables, names)) {
        TomlTable t;
        std::string err;

        INFO(file);
        REQUIRE_MESSAGE(toml_parse(text, t, err), err);
        REQUIRE_MESSAGE(read_table_file(file, t, names, again, err), err);
    }
    CHECK(again == tables);
}

TEST_CASE("game tables: a row says what its numbers are, each once")
{
    const auto files = table_files(some_tables(), names);

    CHECK(files.at("treasures").find("[500, [20], [20, 21, 20]], # Item 20, Item 21\n") != std::string::npos);
    CHECK(files.at("special-armor").find("[57, \"items/helmet_godly.1\"], # Item 57\n") != std::string::npos);
    CHECK(files.at("labyrinth").find("[50, 60, 7], # Npc 7\n") != std::string::npos);
    CHECK(files.at("labyrinth").find("[70, 80, 0],\n") != std::string::npos);
}

TEST_CASE("game tables: a file with a mistake is refused, and the reason names the row")
{
    struct Bad {
        const char *file, *text, *why;
    };
    const Bad bad[] = {
            {"treasures", "stone_piles = [[20], [100]]", "stone_piles, row 2: there is no item template 100"},
            {"treasures", "stone_piles = [[]]", "stone_piles, row 1: expected a list of items"},
            {"treasures", "stone_piles = [20]", "stone_piles, row 1: expected [...]"},
            {"treasures", "treasures = [[5, [20], [21]], [5, [20], [21]]]", "treasures, row 2: the rows go from much"},
            {"treasures", "crystal_finds = [[0, 0, [20]]]", "crystal_finds, row 1: once in: a number from 1"},
            {"gear", "armor = [[40, 30, 31, 32, 33, 34]]", "armor, row 1: expected [agility and strength"},
            {"gear", "weapons = [[\"Nonsense\", 1, 1, 1, 36]]", "weapons, row 1: expected a skill's name"},
            {"soulstone", "skills = [\"Sword\", 3]", "skills: expected a skill's name"},
            {"soulstone", "changes = [[50, 100, 0, 0]]", "changes, row 1: there is no item template 100"},
            {"rare-weapons", "rare_weapons = [[36, 41, 42, 43]]", "rare_weapons, row 1: expected [plain weapon"},
            {"special-armor", "special_armor = [[57, \"icons/bow\"]]",
             "special_armor, row 1: there is no sprite icons/bow"},
            {"special-armor", "special_armor = [[57, 840]]", "special_armor, row 1: expected a sprite's name"},
            {"labyrinth", "parts = [[50, 60, 10]]", "parts, row 1: there is no character template 10"},
            {"labyrinth", "parts = [[0, 60, 7]]", "parts, row 1: x: a number from 1"},
            {"labyrinth", "treasures = []", "not a table this file has: treasures"},
            {"else", "", "not a file of tables"},
    };

    for (const Bad &b : bad) {
        const std::string why = refused(b.file, b.text);

        INFO(b.text, " -> ", why);
        CHECK(why.find(b.why) == 0);
    }
}
