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
 * #help (game/commands/command_help.cpp): every command but the guards has its
 * help, its list line fits the old client's 48 columns, and #help shows
 * each character the commands it may use.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "game/commands/commands.h"
#include "game/commands/chat_command.h"

#include "command_speaker.h"

TEST_CASE("#help: every command but the guards has its help, fitting 48 columns")
{
    for (const ChatCommand *e : chat_commands()) {
        std::string cmd = std::string("#") + e->name;
        INFO(cmd);
        if (!e->section) {
            continue; /* a guard: it only stops a shortened name */
        }
        CHECK(*e->summary);
        CHECK(*e->detail);
        CHECK(help_line(*e).size() <= 48);
        for (const ChatCommand *o : chat_commands()) { /* one line per name and rank */
            bool other = o == e || o->who != e->who || strcmp(o->name, e->name);
            CHECK(other);
        }
    }
}

TEST_CASE("#help <command>: found the way the command is, for who asks")
{
    BlankWorld w;
    Character player = make_player({});

    const ChatCommand *h = help_for(player, "gt");
    REQUIRE(h);
    CHECK(std::string(h->name) == "gtell");
    h = help_for(player, "password");
    REQUIRE(h);
    CHECK(h->who == Who::anyone);
    CHECK(help_for(player, "s") == nullptr); /* stops at the guard row, as #s does */
    CHECK(help_for(player, "kick") == nullptr);
    CHECK(help_for(player, "zzz") == nullptr);

    player->flags |= CF_GOD;
    h = help_for(player, "password");
    REQUIRE(h);
    CHECK(h->who == Who::god);
    h = help_for(player, "kick");
    REQUIRE(h);
    CHECK(std::string(h->name) == "kick");
}

TEST_CASE("#help: the list shows the commands one may use")
{
    BlankWorld w;
    Speaker ann({.name = "Ann"});

    std::string t = ann.say("help");
    CHECK(has(t, "#gtell <text>"));
    CHECK(has(t, "#balance"));
    CHECK_FALSE(has(t, "#kick"));
    CHECK_FALSE(has(t, "Gods:"));

    t = ann.say("help #gold");
    CHECK(has(t, "onto your mouse cursor"));
    t = ann.say("help nosuchthing");
    CHECK(has(t, "There is no command #nosuchthing."));

    ann.c->flags |= CF_GOD | CF_IMP | CF_STAFF;
    t = ann.say("help");
    CHECK(has(t, "Staff:"));
    CHECK(has(t, "Imps:"));
    CHECK(has(t, "Gods:"));
    CHECK(has(t, "#perase <player>"));
    CHECK_FALSE(has(t, "Greater gods:"));
}
