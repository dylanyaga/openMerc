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
 * The imps' # commands that act on the ban list, on what a monster says and
 * whom it fights, and on who plays whom (game/commands/imp.cpp, god_creatures.cpp,
 * ban_list.cpp), said by an imp on a blank world.
 */
#include "testutil.h"

#include <string>

#include "core/server.h"
#include "app/game.h"
#include "core/helper.h"
#include "game/commands/chat_command.h"

#include "fixture.h"
#include "command_speaker.h"

TEST_CASE(
        "#addban, #listban and #delban: an imp bans the networks a player logged in from, and lifts the ban by number")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 3});

    pat->player.login_nets[0] = 10 | (20 << 8) | (30 << 16) | (40 << 24);
    CHECK(imp.say("listban").empty());
    CHECK(has(imp.say("addban " + num(pat)), "Banned Pat (10.20.30.40)"));
    CHECK(has(imp.say("addban " + num(pat)), "Pat is already banned"));
    CHECK(has(imp.say("listban"), "Pat        10.20.30.40 (Ivy)"));
    CHECK(has(imp.say("delban 99"), "Number out of bounds."));
    CHECK(has(imp.say("delban 0"), "Done."));
    CHECK(imp.say("listban").empty());
}

TEST_CASE("#addban and #delban: staff cannot ban or lift a ban")
{
    BlankWorld w;
    Speaker st({.name = "Sam", .flags = CF_STAFF});

    CHECK(has(st.say("addban 1"), "Unknown command #addban"));
    CHECK(has(st.say("delban 0"), "Unknown command #delban"));
}

TEST_CASE("#force: a monster says what it is told; players only by a god; an empty text or name is asked for")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Speaker pat({.name = "Pat", .x = ARENA_X + 4}, MAXPLAYER - 2);
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2});

    CHECK(has(imp.say("force"), "#FORCE whom?"));
    CHECK(has(imp.say("force 0 hi"), "No such character."));
    CHECK(has(imp.say("force " + num(rat)), "#FORCE Rat to what?"));
    CHECK(has(imp.say("force " + num(rat) + " squeak"), "Rat was forced."));
    CHECK(has(all_told(pat.ear), "Rat: \"squeak\""));
    CHECK(has(imp.say("force " + num(pat.c) + " hello"), "Not allowed to #FORCE players."));
    imp.c->flags |= CF_GOD;
    CHECK(has(imp.say("force " + num(pat.c) + " hello"), "Pat was forced."));
}

TEST_CASE("#enemy: makes a monster an enemy of a character, lists its enemies, and removes one named twice")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 4});
    Character other = make_npc({.name = "Cat", .x = ARENA_X + 6});

    rat->any.group = 1;
    other->any.group = 1;
    CHECK(has(imp.say("enemy"), "Make whom the enemy of whom?"));
    CHECK(has(imp.say("enemy 0"), "No such character: '0'."));
    CHECK(has(imp.say("enemy " + num(pat)), "#ENEMY only works on NPCs; Pat is a player."));
    CHECK(has(imp.say("enemy " + num(rat) + " " + num(other)), "Rat refuses to fight Cat."));
    CHECK(has(imp.say("enemy " + num(rat) + " " + num(pat)), "Pat is now an enemy of Rat."));
    CHECK(rat.as_npc().has_enemy(pat));
    CHECK(has(imp.say("enemy " + num(rat) + " " + num(pat)), "Removed Pat from Rat's enemy list."));
    CHECK_FALSE(rat.as_npc().has_enemy(pat));
}

TEST_CASE("#enemy: the monster says its words for a new enemy")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 4});

    rat->any.group = 1;
    copy_text(rat->npc.say_enemy, "I will bite you, %s!");
    const std::string text = imp.say("enemy " + num(rat) + " " + num(pat));

    CHECK(has(text, "I will bite you, Pat!"));
    CHECK(has(text, "Pat is now an enemy of Rat."));
}

TEST_CASE("#enemy: a number nobody uses is refused")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 2});

    CHECK(has(imp.say("enemy 4000"), "That character is currently not in use."));
    CHECK(has(imp.say("enemy " + num(rat) + " 4000"), "That character is currently not in use."));
}

TEST_CASE("#usurp and #exit: an imp plays a monster, and gets back to his own body")
{
    BlankWorld w;
    Speaker imp({.name = "Ivy", .flags = CF_IMP});
    Character rat = make_npc({.name = "Rat", .x = ARENA_X + 6});
    Character pat = make_player({.name = "Pat", .x = ARENA_X + 4});

    CHECK(has(imp.say("usurp " + num(pat)), "is not an NPC."));
    imp.say("usurp " + num(rat));
    CHECK(rat.has(CF_USURP));
    CHECK(rat->any.usurped_by == imp.c.nr());
    CHECK(imp.c.has(CF_CCP));
    CHECK(imp.c->player.afk == 1);
    CHECK(rat->connection == imp.ear.nr);
    CHECK(imp.c->connection == 0u); /* he is logged out of his own body */

    char line[] = "exit";

    rat.command(line);
    CHECK_FALSE(rat.has(CF_USURP));
    CHECK_FALSE(imp.c.has(CF_CCP));
    CHECK(imp.c->connection == rat->connection);
    CHECK(imp.ear.c.usnr == imp.c.nr());
    CHECK(imp.c->player.afk == 0);
    CHECK(abs(imp.c->x - TEMPLE_OF_SKUA.x) <= 2); /* back at the temple */
    CHECK(abs(imp.c->y - TEMPLE_OF_SKUA.y) <= 2);
}
