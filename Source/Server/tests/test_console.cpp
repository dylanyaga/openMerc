/*
 * Console commands (console.cpp), run through console_test_command() as if
 * typed in an attached session.
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>

#include "core/server.h"
#include "storage/checkpoint.h"
#include "app/console.h"
#include "core/world.h"

static std::string run(const char *line)
{
    return console_test_command(line);
}

static bool has(const std::string &out, const char *text)
{
    return out.find(text) != std::string::npos;
}

TEST_CASE("console: help, unknown commands, in-game prefixes")
{
    OpenWorld w;

    CHECK(has(run("help"), "Console commands:"));
    CHECK(has(run("?"), "Console commands:"));
    CHECK(has(run("bogus"), "Unknown command \"bogus\""));
    CHECK(has(run("#who"), "connection(s).")); /* /cmd and #cmd work too */
    CHECK(has(run("/stats"), "Up "));
    CHECK(run("   ").empty()); /* blank line: nothing */
}

TEST_CASE("console: only commands that change nothing may be shortened")
{
    OpenWorld w;

    CHECK(has(run("st"), "Up "));               /* stats */
    CHECK(has(run("he"), "Console commands:")); /* help */
    CHECK(has(run("sh"), "Type the whole command for that: shutdown."));
    CHECK(has(run("ki"), "Type the whole command for that: kick."));
    CHECK(has(run("s"), "could be:"));
    CHECK(has(run("s"), "shutdown"));
    CHECK(has(run("STATS"), "Up ")); /* case-insensitive */
}

TEST_CASE("console: who / stats / info / find")
{
    OpenWorld w;
    std::string out;

    CHECK(has(run("who"), "0 connection(s)."));
    out = run("stats");
    CHECK(has(out, "player(s) online"));
    CHECK(has(out, "Traffic:"));

    int npc = first_npc();

    out = run(("info " + std::to_string(npc)).c_str());
    CHECK(has(out, world.chars[npc].name));
    CHECK(has(out, "NPC from template"));
    CHECK(has(run("info 1"), "Dorun")); /* the test world's first player */
    CHECK(has(run("info"), "Usage: info"));
    CHECK(has(run("info 999999"), "No character"));
    CHECK(has(run("info Nosuchnamezz"), "No character named"));

    out = run("find Gatekeeper");
    CHECK(has(out, "template    51  Gatekeeper"));
    CHECK(has(run("find x"), "at least 2 letters"));
    CHECK(has(run("find Qqqzzxx"), "Nothing found."));
}

TEST_CASE("console: say / kick / reset-password / respawn argument handling")
{
    OpenWorld w;

    CHECK(has(run("say"), "Usage: say"));
    CHECK(has(run("say hello world"), "")); /* announces; no reply needed */
    CHECK(has(run("kick"), "Usage: kick"));
    CHECK(has(run("kick Nosuchnamezz"), "No player named"));
    CHECK(has(run("reset-password"), "Usage:"));
    CHECK(has(run("reset-password Nosuchnamezz"), "no player named"));
    CHECK(has(run("respawn"), "Usage:"));
    CHECK(has(run("respawn 99999"), "there is no template"));
    CHECK(has(run("respawn 7"), "Template 7"));
    CHECK(v(world.globals->reset_char) == 7);
    world.globals->reset_char = 0;
}

TEST_CASE("console: ban / bans / unban")
{
    OpenWorld w;
    std::string out;

    for (int n = 0; n < 250; n++) {
        ban_remove(n);
    }
    CHECK(has(run("bans"), "0 ban(s)."));
    CHECK(has(run("ban"), "Usage: ban"));
    CHECK(has(run("ban 10.20.30.40"), "Banned 10.20.30.40"));
    CHECK(has(run("ban 10.20.30.41"), "already banned"));
    CHECK(has(run("ban 300.1.1.1"), "No character named")); /* not an address, and not character 300 */
    CHECK(has(run("info 12abc"), "No character named"));    /* only all digits is a number */
    CHECK(has(run(("ban " + std::to_string(first_npc())).c_str()), "is not a player"));
    out = run("bans");
    CHECK(has(out, "10.20.30.40"));
    CHECK(has(out, "1 ban(s)."));
    CHECK(has(run("unban"), "Usage: unban"));
    CHECK(has(run("unban 77"), "No ban number 77"));
    CHECK(has(run("unban 0"), "Removed ban 0"));
    CHECK(has(run("bans"), "0 ban(s)."));
}

TEST_CASE("console: planned shutdown, cancel, usage")
{
    OpenWorld w;
    extern volatile int quit;

    CHECK(has(run("shutdown cancel"), "No shutdown is planned."));
    CHECK(has(run("shutdown 0"), "Usage: shutdown"));
    CHECK(has(run("shutdown 2000"), "Usage: shutdown"));
    CHECK(has(run("shutdown 5x"), "Usage: shutdown"));
    CHECK(has(run("shutdown 5 update"), "Shutdown in 5 minute(s)"));
    CHECK(has(run("stats"), "Shutdown planned in "));
    CHECK(has(run("stats"), ": update"));
    CHECK(has(run("shutdown cancel"), "Shutdown cancelled."));
    CHECK_FALSE(has(run("stats"), "Shutdown planned"));
    CHECK(quit == 0); /* nothing actually shut down */
}

TEST_CASE("console: detach, log, config reload, save")
{
    OpenWorld w;

    CHECK(has(run("detach"), "Detached")); /* a client session leaves */
    CHECK(has(run("exit"), "Detached"));
    CHECK(has(run("log 0"), "Usage: log"));
    CHECK(has(run("log 99999"), "Usage: log"));
    xlog("a line for the console log test");
    CHECK(has(run("log 50"), "a line for the console log test"));
    CHECK(has(run("config"), "Usage: config reload"));
    CHECK(has(run("config reload"), "Reloaded server.conf"));
    CHECK(has(run("save"), "The world is saved in world.db"));
    checkpoint_finish();
}

TEST_CASE("console: the command names for Tab completion")
{
    auto names = console_command_names();

    CHECK(std::find(names.begin(), names.end(), "shutdown") != names.end());
    CHECK(std::find(names.begin(), names.end(), "reset-password") != names.end());
    CHECK(std::find(names.begin(), names.end(), "?") == names.end());
}
