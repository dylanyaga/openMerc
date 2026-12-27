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
 * The player commands (app/player_commands.h): the list, a record as TOML, and what may be changed of it.
 */
#include "testutil.h"

#include "Common/login_file.h"
#include "Common/player_fields.h"
#include "Common/quote.h"
#include "Common/record_fields.h"
#include "Common/toml.h"
#include "app/app.h"
#include "app/player_commands.h"
#include "core/server.h"
#include "fixture.h"

namespace {

/* player-set with these lines, as the command line passes them on */
int set(int nr, const std::string &toml, std::string &msg)
{
    return player_set(
            (std::to_string(nr) + " " + quote_bytes((const unsigned char *)toml.data(), toml.size(), TOML_ESCAPE))
                    .c_str(),
            msg);
}

} // namespace

TEST_CASE("players: every player and nobody else, or those with the text in their name")
{
    BlankWorld w;
    std::string msg;
    const Character ann = make_player({.name = "Ann"}), bob = make_player({.name = "Bob", .x = ARENA_X + 2});

    make_npc({.name = "Annoying Guard", .x = ARENA_X + 4});
    ann->points_tot = 5000;
    ann->used = USE_ACTIVE;
    bob->used = USE_NONACTIVE;
    bob->logout_date = 77;
    CHECK(players_list("", msg) == 0);
    CHECK(msg == std::to_string(ann.nr()) + "\tAnn\t5000\t1\t0\n" + std::to_string(bob.nr()) + "\tBob\t0\t0\t77");
    CHECK(players_list("OB", msg) == 0);
    CHECK(msg.find("Bob") != std::string::npos);
    CHECK(msg.find("Ann") == std::string::npos);
    CHECK(players_list("zzz", msg) == 0);
    CHECK(msg.empty());
}

TEST_CASE("player: the record by number or whole name; an NPC is no player")
{
    BlankWorld w;
    std::string msg, err;
    const Character ann = make_player({.name = "Ann"}), guard = make_npc({.name = "Guard", .x = ARENA_X + 2});
    TomlTable t;

    ann->gold = 1234;
    REQUIRE(player_show("ann", msg) == 0);
    REQUIRE(toml_parse(msg, t, err));
    CHECK(toml_find(t, "gold")->integer == 1234);
    CHECK(toml_find(t, "name")->string == "Ann");
    CHECK(player_show(std::to_string(ann.nr()).c_str(), msg) == 0);
    CHECK(player_show("An", msg) == 1);
    CHECK(player_show(std::to_string(guard.nr()).c_str(), msg) == 1);
    CHECK(player_show("0", msg) == 1);
    CHECK(player_show("99999999999999", msg) == 1);
}

TEST_CASE("player-set: the named fields change and nothing else; what changed is said")
{
    BlankWorld w;
    std::string msg;
    const Character ann = make_player({.name = "Annabel"});
    const short x = ann->x;

    ann->luck = 5;
    REQUIRE(set(ann.nr(), "gold = 500\nname = \"Ann\"\nplayer_bank = 7\n", msg) == 0);
    CHECK(msg == "changed name, gold, player_bank of Ann (" + std::to_string(ann.nr()) + ")");
    CHECK(ann->gold == 500);
    CHECK(std::string(ann->name) == "Ann");
    CHECK(ann->name[5] == 0); /* nothing of the longer name stays behind the new one */
    CHECK(ann->player.bank == 7);
    CHECK(ann->luck == 5);
    CHECK(ann->x == x);
    CHECK(set(ann.nr(), "gold = 500", msg) == 0);
    CHECK(msg == "nothing changed");
}

TEST_CASE("player and player-set: a sprite goes by its name")
{
    BlankWorld w;
    std::string msg;
    const Character ann = make_player({.name = "Ann"});

    REQUIRE(game().sprites.add(2000, "characters/ratling"));
    REQUIRE(game().sprites.add(40000, "characters/skeleton"));
    ann->sprite = 2000;
    ann->sprite_override = 0;
    REQUIRE(set(ann.nr(), "sprite_override = \"characters/skeleton\"", msg) == 0);
    CHECK(msg == "changed sprite_override of Ann (" + std::to_string(ann.nr()) + ")");
    CHECK(ann->sprite_override == 40000);
    REQUIRE(player_show("Ann", msg) == 0);
    CHECK(msg.find("= \"characters/ratling\"") != std::string::npos);
    CHECK(msg.find("= \"characters/skeleton\"") != std::string::npos);
    CHECK(set(ann.nr(), "gold = 5\nsprite = \"characters/gone\"", msg) == 1);
    CHECK(msg == "line 2: sprite: there is no sprite characters/gone");
    CHECK(set(ann.nr(), "sprite = 40000", msg) == 1);
    CHECK(ann->sprite == 2000);
    CHECK(ann->gold != 5);
    REQUIRE(set(ann.nr(), "sprite_override = \"\"", msg) == 0);
    CHECK(ann->sprite_override == 0);
}

TEST_CASE("player-set: what is wrong changes nothing at all")
{
    BlankWorld w;
    std::string msg;
    const Character ann = make_player({.name = "Ann"});

    make_player({.name = "Bob", .x = ARENA_X + 2});
    ann->temple_x = ann->temple_y = ann->tavern_x = ann->tavern_y = 512;
    ann->gold = 1;
    for (const char *bad : {"x = 5",
                            "item = [1]",
                            "used = 0",
                            "pass1 = 3",
                            "citem = 9",
                            "state_spawned_by = 1",
                            "nonsense = 1",
                            "luck = 5000000000",
                            "alpha = 256",
                            "alignment = -40000",
                            "attrib = [1, 2]",
                            "name = \"\"",
                            "name = \"bob\"",
                            "name = \"123\"",
                            "name = \"0123456789012345678901234567890123456789\"",
                            "temple_x = 0",
                            "tavern_y = 1023",
                            "kindred = 384",
                            "kindred = 3",
                            "flags = 0",
                            "luck = "}) {
        CAPTURE(std::string(bad));
        CHECK(set(ann.nr(), std::string("gold = 99\n") + bad, msg) == 1);
        CHECK_FALSE(msg.empty());
        CHECK(ann->gold == 1); /* the good line is not taken either */
        CHECK(std::string(ann->name) == "Ann");
    }
    CHECK(player_set("", msg) == 1);
    CHECK(player_set(std::to_string(ann.nr()).c_str(), msg) == 1);
    CHECK(player_set((std::to_string(ann.nr()) + " gold = 5").c_str(), msg) == 1); /* not a quoted string */
    CHECK(set(9999, "gold = 5", msg) == 1);
}

TEST_CASE("every field that can be set of a player is a field of the record")
{
    for (const char *f : PLAYER_FIELDS) {
        bool found = false;

        CAPTURE(std::string(f));
        for (const RecordField &r : character_record) {
            found = found || std::string(r.column) == f;
        }
        CHECK(found);
    }
}

TEST_CASE("a login file: number, keys, name and template, 56 bytes")
{
    const std::string f = login_file(0x0102, 3, 0x7fffffff, "Ann", 24);

    REQUIRE(f.size() == 56);
    CHECK(f.substr(0, 4) == std::string("\x02\x01\x00\x00", 4));
    CHECK(f.substr(8, 4) == "\xff\xff\xff\x7f");
    CHECK(f.substr(12, 4) == std::string("Ann\0", 4));
    CHECK(f[51] == 0);
    CHECK(f[52] == 24);
    CHECK(login_file(1, 2, 3, std::string(60, 'n'), 4).size() == 56);
}
