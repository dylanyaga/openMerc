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
#include "fixture.h"
#include "net/connection.h"
#include "app/game.h"
#include "game/commands/commands.h"
#include "game/commands/chat_command.h"

#include "characterize.h"

TEST_CASE("#help: every command but the guards has its help, fitting 48 columns")
{
    int listed = 0, guards = 0;
    for (const ChatCommand *e : chat_commands()) {
        std::string cmd = std::string("#") + e->name;
        INFO(cmd);
        if (!e->section) {
            guards++;
            continue;
        }
        listed++;
        CHECK(*e->summary);
        CHECK(*e->detail);
        CHECK(help_line(*e).size() <= 48);
        for (const ChatCommand *o : chat_commands()) { /* one line per name and rank */
            bool other = o == e || o->who != e->who || strcmp(o->name, e->name);
            CHECK(other);
        }
    }
    CHECK(listed == 128);
    CHECK(guards == 8);
}

TEST_CASE("#help <command>: found the way the command is, for who asks")
{
    BlankWorld w;
    Character player(1352);
    player->flags = (player->flags & ~(CF_GOD | CF_IMP | CF_STAFF | CF_USURP | CF_GREATERGOD | CF_CREATOR)) | CF_PLAYER;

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
    const int litan = 1352;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    Character c(litan);
    c->flags = (c->flags & ~(CF_GOD | CF_IMP | CF_STAFF | CF_USURP | CF_GREATERGOD | CF_CREATOR)) | CF_PLAYER;

    auto said = [&](const char *line) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s", line);
        c->player.say_count = 0;
        capture_stderr([&] { c.command(buf); });
        return ear.text();
    };

    std::string t = said("help");
    CHECK(t.find("#gtell <text>") != std::string::npos);
    CHECK(t.find("#balance") != std::string::npos);
    CHECK(t.find("#kick") == std::string::npos);
    CHECK(t.find("Gods:") == std::string::npos);

    t = said("help #gold");
    CHECK(t.find("onto your mouse cursor") != std::string::npos);
    t = said("help nosuchthing");
    CHECK(t.find("There is no command #nosuchthing.") != std::string::npos);

    c->flags |= CF_GOD | CF_IMP | CF_STAFF;
    t = said("help");
    CHECK(t.find("Staff:") != std::string::npos);
    CHECK(t.find("Imps:") != std::string::npos);
    CHECK(t.find("Gods:") != std::string::npos);
    CHECK(t.find("#perase <player>") != std::string::npos);
    CHECK(t.find("Greater gods:") == std::string::npos);
}
