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
 * reset-password / respawn (admin_commands.cpp), the ban list (ban_list.cpp), and
 * helper functions used everywhere (helper.cpp, do.cpp).
 */
#include "testutil.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "app/game.h"
#include "core/server.h"
#include "fixture.h"
#include "app/cli.h"
#include "app/console.h"
#include "core/world.h"
#include "core/helper.h"

/* the repo's world has no players: make one in a free slot */
static int make_player(const char *name)
{
    for (int n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            memset((void *)&world.chars[n], 0, sizeof(world.chars[n]));
            world.chars[n].used = USE_NONACTIVE;
            world.chars[n].flags = CF_PLAYER;
            snprintf(world.chars[n].name, sizeof(world.chars[n].name), "%s", name);
            return n;
        }
    }
    FAIL("no free character slot");
    return 0;
}

static void clear_bans(void)
{
    for (int n = 0; n < 250; n++) {
        ban_remove(n);
    }
}

TEST_CASE("admin_reset_password: new random 31-bit keys, players only")
{
    OpenWorld w;
    std::string msg;
    int cn = make_player("Testplayer");

    world.chars[cn].pass1 = 1;
    world.chars[cn].pass2 = 2;
    REQUIRE(admin_reset_password("testplayer", msg) == 0); /* name ignores case */
    CHECK(msg.find("Testplayer") != std::string::npos);
    CHECK(v(world.chars[cn].pass1) != 1);
    CHECK(v(world.chars[cn].pass2) != 2);
    CHECK(v(world.chars[cn].pass1) <= 0x7fffffffu);
    CHECK(v(world.chars[cn].pass2) <= 0x7fffffffu);

    unsigned int first = world.chars[cn].pass1;
    REQUIRE(admin_reset_password("Testplayer", msg) == 0);
    CHECK(v(world.chars[cn].pass1) != first); /* the old tool gave the same keys every time */

    CHECK(admin_reset_password("Nobody", msg) == 1);
    CHECK(msg.find("no player") != std::string::npos);
    CHECK(admin_reset_password(world.chars[first_npc()].name, msg) == 1);
}

TEST_CASE("admin_respawn: number, name search, and the refusals")
{
    OpenWorld w;
    std::string msg;

    world.globals->reset_char = 0;
    REQUIRE(admin_respawn("7", true, msg) == 0);
    CHECK(v(world.globals->reset_char) == 7);
    CHECK(msg.find("will be reset.") != std::string::npos);
    REQUIRE(admin_respawn("7", false, msg) == 0);
    CHECK(msg.find("when the server next runs") != std::string::npos);

    world.globals->reset_char = 0;
    CHECK(admin_respawn("99999", true, msg) == 1);
    CHECK(admin_respawn("0", true, msg) == 1);
    CHECK(admin_respawn("1", true, msg) == 1); /* Blank Template: does not respawn */
    CHECK(msg.find("does not respawn") != std::string::npos);
    CHECK(v(world.globals->reset_char) == 0);

    REQUIRE(admin_respawn("Gatekeeper", true, msg) == 0);
    CHECK(msg.find("51: Gatekeeper") != std::string::npos);
    CHECK(admin_respawn("NoSuchTemplateName", true, msg) == 1);
}

TEST_CASE("ban list: add by address and by player, duplicates, remove")
{
    BlankWorld w;
    std::string msg;
    unsigned int addr = 10 | (1 << 8) | (2 << 16) | (3u << 24); /* 10.1.2.3 */
    int cn = make_player("Banme");

    clear_bans();
    CHECK(ban_list().empty());
    CHECK(ban_address("Test", addr, msg) == 1);
    CHECK(msg.find("10.1.2.3") != std::string::npos);
    CHECK(ban_address("Test", addr ^ (99u << 24), msg) == 0); /* same class C: already banned */
    CHECK(msg.find("already") != std::string::npos);
    REQUIRE(ban_list().size() == 1);
    CHECK(game().bans.is_banned((int)(addr ^ (7u << 24))));

    world.chars[cn].player.login_nets[0] = (int)(192 | (168 << 8) | (5 << 16));
    world.chars[cn].player.login_nets[1] = (int)addr; /* already banned */
    CHECK(ban_character("Test", cn, msg) == 1);
    CHECK(ban_list().size() == 2); /* (saved by the storage with the next snapshot: test_globals_db) */

    CHECK(ban_remove(0));
    CHECK_FALSE(ban_remove(0));
    CHECK_FALSE(ban_remove(9999));
    CHECK(ban_list().size() == 1);
    CHECK_FALSE(game().bans.is_banned((int)addr));
    clear_bans();
}

TEST_CASE("ranks: where each rank starts, and the points to the next one")
{
    CHECK(Ranks::rank_of(0) == 0);
    CHECK(Ranks::rank_of(49) == 0);
    CHECK(Ranks::rank_of(50) == 1);
    CHECK(Ranks::rank_of(849) == 1);
    CHECK(Ranks::rank_of(850) == 2);
    CHECK(Ranks::rank_of(4900) == 3);
    int last = 0;
    for (int p = 0; p < 100000000; p = p * 3 + 7) {
        int r = Ranks::rank_of(p);

        CHECK(r >= last); /* never goes down */
        CHECK(r < RANKS);
        last = r;
    }
    /* to_next: exactly the points that reach the next rank */
    CHECK(Ranks::to_next(0) == 50);
    CHECK(Ranks::to_next(49) == 1);
    CHECK(Ranks::to_next(50) == 800); /* rank 2 starts at 850 */
    CHECK(Ranks::to_next(849) == 1);
    CHECK(Ranks::to_next(80977099) == 1);
    CHECK(Ranks::to_next(80977100) == 0); /* the highest rank */
    CHECK(Ranks::to_next(2000000000) == 0);
    for (int p = 0; p < 90000000; p = p * 2 + 13) {
        int r = Ranks::rank_of(p), need = Ranks::to_next(p);

        INFO("points ", p);
        if (r >= RANKS - 1) {
            CHECK(need == 0);
            continue;
        }
        CHECK(Ranks::rank_of(p + need) == r + 1);
        CHECK(Ranks::rank_of(p + need - 1) == r);
    }
    CHECK(who_rank_name[0] != nullptr);
    CHECK(rank_name[RANKS - 1] != nullptr);
}

TEST_CASE("prefix(): the god-command abbreviation rule")
{
    CHECK(prefix("he", "help"));
    CHECK(prefix("help", "help"));
    CHECK_FALSE(prefix("helpx", "help"));
    CHECK_FALSE(prefix("hx", "help"));
    CHECK_FALSE(prefix("", "help")); /* empty never matches */
}

TEST_CASE("Character::find: exact names and unique prefixes")
{
    BlankWorld w;
    int a = make_player("Zyxwvutest");
    int b = make_player("Zyxwvuother");

    CHECK(Character::find("Zyxwvutest").nr() == a);
    CHECK(Character::find("zyxwvuOTHER").nr() == b);
    CHECK(Character::find("z").nr() == 0); /* too short */
    CHECK(Character::find("Nosuchcharacterzz").nr() == 0);
}
