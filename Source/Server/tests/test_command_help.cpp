/*
 * #help (game/command_help.cpp): the help table matches the command table
 * row for row, its list lines fit the old client's 48 columns, and #help
 * shows each character the commands it may use.
 */
#include "testutil.h"

#include <string.h>

#include <string>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "game/commands.h"

#include "characterize.h"

TEST_CASE("#help: one help row per command with a handler, same name and rank")
{
    for (int n = 0; n < god_command_count; n++) {
        const GodCommand &e = god_commands[n];
        if (!e.run) {
            continue;
        }
        int found = 0;
        for (int k = 0; k < command_help_count; k++) {
            if (command_help[k].who == e.who && !strcmp(command_help[k].name, e.name)) {
                found++;
            }
        }
        std::string cmd = std::string("#") + e.name;
        INFO(cmd);
        CHECK(found == 1);
    }
    for (int k = 0; k < command_help_count; k++) {
        const CommandHelp &h = command_help[k];
        bool found = false;
        for (int n = 0; n < god_command_count; n++) {
            if (god_commands[n].run && god_commands[n].who == h.who && !strcmp(god_commands[n].name, h.name)) {
                found = true;
            }
        }
        INFO(help_line(h));
        CHECK(found);
        CHECK(*h.summary);
        CHECK(*h.detail);
        CHECK(help_line(h).size() <= 48);
    }
}

TEST_CASE("#help <command>: found the way the command is, for who asks")
{
    OpenWorld w;
    Character player(1344);
    player->flags = (player->flags & ~(CF_GOD | CF_IMP | CF_STAFF | CF_USURP | CF_GREATERGOD | CF_CREATOR)) | CF_PLAYER;

    const CommandHelp *h = help_for(player, "gt");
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
    OpenWorld w;
    const int litan = 1344;
    Listener ear(MAXPLAYER - 1);
    ear.attach(litan);
    ear.c.state = LoginState::normal;
    Character c(litan);
    c->flags = (c->flags & ~(CF_GOD | CF_IMP | CF_STAFF | CF_USURP | CF_GREATERGOD | CF_CREATOR)) | CF_PLAYER;

    auto said = [&](const char *line) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s", line);
        c->data[CHD_SAYCOUNT] = 0;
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
