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
 * What is kept away from the game: the list of banned nets, changed by gods
 * and the console (game/session/ban_list.cpp), and names and words players
 * may not use (name_filter.cpp); and the message of the day every client is
 * greeted with (motd.cpp).
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "app/game.h"
#include "game/session/ban_list.h"

#include "command_speaker.h"

namespace {

/* 10.0.n.last */
unsigned int net(int n, int last = 1)
{
    return 10u | (unsigned)n / 256 << 8 | (unsigned)(n % 256) << 16 | (unsigned)last << 24;
}

/* a god who bans, and the one he bans */
struct Bans {
    BlankWorld w;
    Speaker god{{.name = "Zeus", .flags = CF_GOD}};
    Character bob = make_player({.name = "Bob", .x = ARENA_X + 2});

    Bans()
    {
        game().bans.clear();
    }
    ~Bans()
    {
        game().bans.clear();
    }
    /* what the god is told when he bans Bob */
    std::string ban()
    {
        god_add_ban(god.c, bob);
        return all_told(god.ear);
    }
    std::string lift(int nr)
    {
        god_del_ban(god.c, nr);
        return all_told(god.ear);
    }
};

} // namespace

TEST_CASE("bans: a god bans every net a player came from, and lifts one by its number")
{
    Bans b;

    CHECK(b.ban().empty()); /* never logged in */
    CHECK(game().bans.size() == 0);
    b.bob->player.login_nets[0] = (int)net(1);
    b.bob->player.login_nets[LOGIN_NETS - 1] = (int)net(2);
    CHECK(b.ban() == "Banned Bob (10.0.1.1)\nBanned Bob (10.0.2.1)\n");
    CHECK(b.ban() == "Bob is already banned\nBob is already banned\n");
    CHECK(ban_list() == std::vector<std::string>{"  0: Bob                  10.0.1.1        (by Zeus)",
                                                 "  1: Bob                  10.0.2.1        (by Zeus)"});
    god_list_ban(b.god.c);
    CHECK(all_told(b.god.ear) == "000: Bob        10.0.1.1 (Zeus)\n001: Bob        10.0.2.1 (Zeus)\n");

    CHECK(b.lift(0) == "Done.\n");
    CHECK(b.lift(0) == "Number out of bounds.\n");
    CHECK(b.lift(2) == "Number out of bounds.\n");
    CHECK(b.lift(3) == "Number out of bounds.\n");
    CHECK(b.lift(-1) == "Number out of bounds.\n"); /* (it once looked in front of the list) */
    CHECK(b.lift(MAXBAN) == "Number out of bounds.\n");
    CHECK(ban_list() == std::vector<std::string>{"  1: Bob                  10.0.2.1        (by Zeus)"});
    b.bob->player.login_nets[0] = (int)net(3);
    CHECK(b.ban() == "Banned Bob (10.0.3.1)\nBob is already banned\n"); /* in the place that is free again */
    CHECK(ban_list()[0] == "  0: Bob                  10.0.3.1        (by Zeus)");
    CHECK(game().bans.size() == 2);
}

TEST_CASE("bans: the whole net is kept out, the last number of the address does not matter, the others do")
{
    Bans b;
    std::string msg;

    CHECK_FALSE(game().bans.is_banned((int)net(1)));
    CHECK(ban_address("Console", net(1, 7), msg) == 1);
    CHECK(msg == "Banned 10.0.1.7 (class C).");
    CHECK(game().bans.is_banned((int)net(1, 7)));
    CHECK(game().bans.is_banned((int)net(1, 250)));
    for (unsigned int other : {net(1) + 1, net(1) + (1u << 8), net(1) + (1u << 16)}) {
        CHECK_FALSE(game().bans.is_banned((int)other));
    }
    CHECK(ban_address("Console", net(1, 8), msg) == 0);
    CHECK(msg == "10.0.1.8 is already banned.");
    b.bob->player.login_nets[0] = (int)net(1, 9);
    CHECK(ban_character("Console", b.bob.nr(), msg) == 0);
    CHECK(msg == "Bob: no new networks to ban (none known, or all banned already).");
    b.bob->player.login_nets[1] = (int)net(2);
    CHECK(ban_character("Console", b.bob.nr(), msg) == 1);
    CHECK(msg == "Banned 10.0.2.1 (class C). ");
    CHECK_FALSE(ban_remove(-1));
    CHECK_FALSE(ban_remove(2));
    CHECK(ban_remove(1));
    CHECK_FALSE(game().bans.is_banned((int)net(2)));
    CHECK(game().bans.is_banned((int)net(1)));
    CHECK(ban_remove(0));
    CHECK_FALSE(ban_remove(0)); /* gone already */
    CHECK_FALSE(game().bans.is_banned((int)net(1)));
}

TEST_CASE("bans: the list holds 249, then gods and the console are told it is full")
{
    Bans b;
    std::string msg;

    for (int n = 1; n < MAXBAN; n++) {
        REQUIRE(ban_address("Console", net(n), msg) == 1);
    }
    CHECK(game().bans.size() == MAXBAN - 1);
    CHECK(ban_address("Console", net(1000), msg) == 0);
    CHECK(msg == "The ban list is full.");
    b.bob->player.login_nets[0] = (int)net(1000);
    CHECK(ban_character("Console", b.bob.nr(), msg) == 0);
    CHECK(msg == "The ban list is full. ");
    CHECK(b.ban() == "Sorry, ban list is full.\n");
    CHECK_FALSE(game().bans.is_banned((int)net(1000)));
    CHECK(ban_remove(100)); /* room again */
    CHECK(b.ban() == "Banned Bob (10.3.232.1)\n");
    CHECK(game().bans.is_banned((int)net(1000)));
    CHECK(game().bans.size() == MAXBAN - 1);
}

/* ---- names and words ---- */

TEST_CASE("bad names: longer than fifteen letters, or with an entry of the list in them, letter for letter")
{
    TempDir dir;
    Cwd cwd(dir.path);
    NameFilter filter;

    CHECK_FALSE(filter.is_bad_name("abcdefghijklmno"));
    CHECK(filter.is_bad_name("abcdefghijklmnop"));
    CHECK_FALSE(filter.is_bad_name("zonk"));
    /* spaces are left out, what is shorter than three letters is no entry */
    write_file("badnames.txt", "zonk\nab\n  q u x  \r\n\nlast");
    filter.load_names();
    for (const char *name : {"zonk", "bezonked", "qux", "lasting"}) {
        INFO(name);
        CHECK(filter.is_bad_name(name));
    }
    for (const char *name : {"", "Zonk", "zon", "ab", "q u x"}) {
        INFO(name);
        CHECK_FALSE(filter.is_bad_name(name));
    }
    write_file("badnames.txt", "other\n");
    CHECK(filter.is_bad_name("zonk"));
    filter.load_names(); /* read again: a new list */
    CHECK_FALSE(filter.is_bad_name("zonk"));
    CHECK(filter.is_bad_name("other"));
    fs::remove("badnames.txt");
    filter.load_names(); /* without the file the old one stays */
    CHECK(filter.is_bad_name("other"));
}

TEST_CASE("bad words: anywhere in a sentence, small or capital, up to 250 letters")
{
    TempDir dir;
    Cwd cwd(dir.path);
    NameFilter filter;

    write_file("badwords.txt", "zonk\nab\nq u x\n");
    filter.load_words();
    for (const std::string &text :
         {std::string("zonk"), std::string("you ZoNKer"), std::string("a qux!"), std::string(246, 'b') + "zonk"}) {
        INFO(text);
        CHECK(filter.is_bad_word(text.c_str()));
    }
    for (const std::string &text : {std::string(""), std::string("zon k"), std::string("cab"), std::string("q u x"),
                                    std::string(247, 'b') + "zonk"}) {
        INFO(text);
        CHECK_FALSE(filter.is_bad_word(text.c_str()));
    }
    const char asked[] = "You ZONK";
    CHECK(filter.is_bad_word(asked));
    CHECK(std::string(asked) == "You ZONK"); /* left as it was written */
    CHECK_FALSE(filter.is_bad_name("zonk")); /* two lists */
    fs::remove("badwords.txt");
    filter.load_words(); /* without the file there are none */
    CHECK_FALSE(filter.is_bad_word("zonk"));
}

/* ---- the message of the day ---- */

TEST_CASE("the message of the day: the first 130 letters of mod.txt, or a wish without one")
{
    TempDir dir;
    Cwd cwd(dir.path);
    MessageOfTheDay motd;
    const std::string line = "Welcome to the test server.\n", longer = std::string(130, 'x') + "yyy";

    motd.load();
    CHECK(std::string(motd.get()) == "Live long and prosper!");
    write_file("mod.txt", line);
    motd.load();
    CHECK(motd.get() == line);
    write_file("mod.txt", longer);
    motd.load();
    CHECK(motd.get() == std::string(130, 'x'));
    write_file("mod.txt", "short");
    motd.load();
    CHECK(std::string(motd.get()) == "short");
    write_file("mod.txt", "");
    motd.load();
    CHECK(std::string(motd.get()).empty());
    fs::remove("mod.txt");
    motd.load();
    CHECK(std::string(motd.get()) == "Live long and prosper!");
    write_file("mod.txt", "x");
    motd.load();
    fs::remove("mod.txt");
    fs::create_directory("mod.txt"); /* opens, but cannot be read */
    motd.load();
    CHECK(std::string(motd.get()) == "Live long and prosper!");
}
