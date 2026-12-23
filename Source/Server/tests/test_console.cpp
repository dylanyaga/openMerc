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
 * Console commands (console.cpp), run through app().console.test_command() as if
 * typed in an attached session.
 */
#include "testutil.h"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "core/server.h"
#include "fixture.h"
#include "app/app.h"
#include "app/console.h"
#include "core/world.h"
#include "app/game_log.h"

static std::string run(const char *line)
{
    return app().console.test_command(line);
}

TEST_CASE("console: help, unknown commands, in-game prefixes")
{
    BlankWorld w;

    CHECK(has(run("help"), "Console commands:"));
    CHECK(has(run("?"), "Console commands:"));
    CHECK(has(run("bogus"), "Unknown command \"bogus\""));
    CHECK(has(run("#who"), "connection(s).")); /* /cmd and #cmd work too */
    CHECK(has(run("/stats"), "Up "));
    CHECK(run("   ").empty()); /* blank line: nothing */
}

TEST_CASE("console: only commands that change nothing may be shortened")
{
    BlankWorld w;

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
    BlankWorld w;
    std::string out;

    CHECK(has(run("who"), "0 connection(s)."));
    out = run("stats");
    CHECK(has(out, "player(s) online"));
    CHECK(has(out, "Traffic:"));

    Character ann = make_player({.name = "Ann"}), rat = make_npc({.name = "Rat", .x = ARENA_X + 1});

    out = run(("info " + num(rat)).c_str());
    CHECK(has(out, "Rat"));
    CHECK(has(out, "NPC from template"));
    CHECK(has(run(("info " + num(ann)).c_str()), "Ann"));
    CHECK(has(run("info"), "Usage: info"));
    CHECK(has(run("info 999999"), "No character"));
    CHECK(has(run("info Nosuchnamezz"), "No character named"));

    define_char_template(51, {.name = "Gatekeeper", .flags = CF_RESPAWN});
    CharTemplate(51)->x = 43;
    CharTemplate(51)->y = 597;
    define_char_template(52, {.name = "Gatekeeper"});
    out = run("find Gatekeeper");
    CHECK(has(out, "template    51  Gatekeeper           NPC at 43,597"));
    CHECK(has(out, "template    52  Gatekeeper           a kind"));
    CHECK(has(run("find x"), "at least 2 letters"));
    CHECK(has(run("find Qqqzzxx"), "Nothing found."));
}

TEST_CASE("console: say / kick / reset-password / respawn argument handling")
{
    BlankWorld w;

    CHECK(has(run("say"), "Usage: say"));
    CHECK(has(run("say hello world"), "")); /* announces; no reply needed */
    CHECK(has(run("kick"), "Usage: kick"));
    CHECK(has(run("kick Nosuchnamezz"), "No player named"));
    CHECK(has(run("reset-password"), "Usage:"));
    CHECK(has(run("reset-password Nosuchnamezz"), "no player named"));
    CHECK(has(run("respawn"), "Usage:"));
    CHECK(has(run("respawn 99999"), "there is no template"));
    define_char_template(7, {.name = "Spider", .flags = CF_RESPAWN});
    CHECK(has(run("respawn 7"), "Template 7"));
    CHECK(v(world.globals->reset_char) == 7);
    world.globals->reset_char = 0;
}

TEST_CASE("console: ban / bans / unban")
{
    BlankWorld w;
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
    CHECK(has(run(("ban " + num(make_npc({.name = "Rat"}))).c_str()), "is not a player"));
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
    BlankWorld w;

    CHECK(has(run("shutdown cancel"), "No shutdown is planned."));
    CHECK(has(run("shutdown 0"), "Usage: shutdown"));
    CHECK(has(run("shutdown 2000"), "Usage: shutdown"));
    CHECK(has(run("shutdown 5x"), "Usage: shutdown"));
    CHECK(has(run("shutdown 5 update"), "Shutdown in 5 minute(s)"));
    CHECK(has(run("stats"), "Shutdown planned in "));
    CHECK(has(run("stats"), ": update"));
    CHECK(has(run("shutdown cancel"), "Shutdown cancelled."));
    CHECK_FALSE(has(run("stats"), "Shutdown planned"));
    CHECK_FALSE(app().quitting()); /* nothing actually shut down */
}

TEST_CASE("console: detach, log, config reload, save")
{
    BlankWorld w;

    CHECK(has(run("detach"), "Detached")); /* a client session leaves */
    CHECK(has(run("exit"), "Detached"));
    CHECK(has(run("log 0"), "Usage: log"));
    CHECK(has(run("log 99999"), "Usage: log"));
    xlog("a line for the console log test");
    CHECK(has(run("log 50"), "a line for the console log test"));
    CHECK(has(run("config"), "Usage: config reload"));
    CHECK(has(run("config reload"), "Reloaded server.conf"));
    const LogEcho before = app().log.echo();
    write_file("server.conf", "console_warnings = 0\n");
    run("config reload");
    CHECK(app().log.echo() == LogEcho::none);
    write_file("server.conf", "");
    run("config reload");
    CHECK(app().log.echo() == LogEcho::warnings);
    app().log.set_echo(before);
    CHECK(has(run("save"), "The world is saved in world.db"));
    app().checkpoints.finish();
}

TEST_CASE("console: the command names for Tab completion")
{
    auto names = Console::command_names();

    CHECK(std::find(names.begin(), names.end(), "shutdown") != names.end());
    CHECK(std::find(names.begin(), names.end(), "reset-password") != names.end());
    CHECK(std::find(names.begin(), names.end(), "?") == names.end());
}

namespace {

int connect_console(void)
{
    struct sockaddr_un addr = {};
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "server.sock");
    REQUIRE(connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0);
    return fd;
}

void send_text(int fd, const std::string &text)
{
    REQUIRE(send(fd, text.data(), text.size(), MSG_NOSIGNAL) == (ssize_t)text.size());
}

/* poll the console and read what fd gets: until <want> arrived, the server
   closed it, or <rounds> x 10 ms */
std::string collect(int fd, const char *want, bool *closed = nullptr, int rounds = 200)
{
    std::string got;

    for (int i = 0; i < rounds; i++) {
        char buf[4096];
        ssize_t n;

        app().console.poll();
        n = recv(fd, buf, sizeof(buf), MSG_DONTWAIT);
        if (n > 0) {
            got.append(buf, (size_t)n);
        } else if (n == 0) {
            if (closed) {
                *closed = true;
            }
            break;
        }
        if (want && got.find(want) != std::string::npos) {
            break;
        }
        usleep(10000);
    }
    return got;
}

int count(const std::string &s, const std::string &part)
{
    int n = 0;

    for (size_t at = s.find(part); at != std::string::npos; at = s.find(part, at + 1)) {
        n++;
    }
    return n;
}

} // namespace

TEST_CASE("console: sessions on server.sock: @once, follow, warnings, echo, detach, the cap, finish")
{
    BlankWorld w;
    LogEcho before = app().log.echo();
    std::string out;
    bool closed = false;

    out = capture_stdout([] { app().console.start(4321); });
    CHECK(has(out, "Server running on port 4321. The log is in "));
    CHECK_FALSE(has(out, "Console ready")); /* stdin is /dev/null: no input */
    CHECK(fs::exists("server.sock"));

    /* @once: the reply, then closed */
    int once = connect_console();
    send_text(once, "@once who\n");
    out = collect(once, nullptr, &closed);
    CHECK(has(out, "0 connection(s)."));
    CHECK(out.back() == ONCE_DONE);
    CHECK(closed);
    close(once);
    once = connect_console();
    send_text(once, "@once player Nobody\n");
    out = collect(once, nullptr, &closed);
    CHECK(has(out, "no player Nobody"));
    CHECK(out.back() == ONCE_FAILED);
    close(once);

    /* follow the log until a line is typed */
    int b = connect_console();
    send_text(b, "log follow\n");
    CHECK(has(collect(b, "Following the log"), "Following the log; press Enter to stop."));
    xlog("a followed line");
    CHECK(has(collect(b, "a followed line"), "a followed line"));
    send_text(b, "\n");
    CHECK(has(collect(b, "(stopped following"), "(stopped following the log)"));

    /* warnings only: at most 10 a minute, then one note; other lines not */
    if (time(NULL) % 60 >= 57) {
        sleep(4); /* the count is per minute: don't straddle one */
    }
    app().log.set_echo(LogEcho::warnings);
    xlog("a quiet line");
    for (int n = 1; n <= 12; n++) {
        xlog("test step %d failed", n);
    }
    out = collect(b, "more warnings this minute");
    CHECK(count(out, "! ") == 11);
    CHECK(count(out, "test step") == 10);
    CHECK(has(out, ": test step 10 failed\n"));
    CHECK(has(out, "! (more warnings this minute: see the log)\n"));
    CHECK_FALSE(has(out, "a quiet line"));

    /* echo all: every line, unmarked */
    app().log.set_echo(LogEcho::all);
    xlog("an echoed line");
    out = collect(b, "an echoed line");
    CHECK(has(out, ": an echoed line\n"));
    CHECK_FALSE(has(out, "! "));
    app().log.set_echo(LogEcho::none);

    /* detach: the reply, then closed */
    send_text(b, "detach\n");
    closed = false;
    out = collect(b, nullptr, &closed);
    CHECK(has(out, "Detached; the server keeps running."));
    CHECK(closed);
    close(b);

    /* the terminal plus 8 clients; a 9th is closed at once */
    int c[9];
    for (int &fd : c) {
        fd = connect_console();
        app().console.poll(); /* accept it: the listen backlog is only 4 */
    }
    closed = false;
    collect(c[8], nullptr, &closed, 50);
    CHECK(closed);
    send_text(c[0], "who\n");
    CHECK(has(collect(c[0], "connection(s)."), "0 connection(s)."));
    send_text(c[7], "who\n");
    CHECK(has(collect(c[7], "connection(s)."), "0 connection(s)."));

    /* finish: queued lines still delivered, then closed, the socket gone */
    app().log.set_echo(LogEcho::all);
    xlog("the last line");
    app().log.set_echo(LogEcho::none);
    app().console.finish();
    CHECK_FALSE(fs::exists("server.sock"));
    for (int i = 0; i < 8; i++) {
        char buf[4096];
        std::string got;
        ssize_t n;

        while ((n = recv(c[i], buf, sizeof(buf), 0)) > 0) {
            got.append(buf, (size_t)n);
        }
        CAPTURE(i);
        CHECK(n == 0);
        CHECK(has(got, "the last line"));
    }
    for (int fd : c) {
        close(fd);
    }
    app().log.set_echo(before);
}

TEST_CASE("console: an attached session that stops reading is dropped once patience runs out, and only that one")
{
    BlankWorld w;
    LogTo log("server.log");
    const LogEcho before = app().log.echo();
    const int patience = app().console.reader_patience;

    capture_stdout([] { app().console.start(4321); });
    int deaf = connect_console(), fine = connect_console();

    send_text(deaf, "log follow\n");
    app().console.poll();
    app().log.set_echo(LogEcho::none);
    for (int n = 0; n < 1500; n++) { /* more than the socket holds */
        xlog("%0800d", n);
    }
    app().console.poll();
    app().console.poll();
    CHECK(read_file("server.log").find("stopped reading") == std::string::npos); /* not yet */

    app().console.reader_patience = 0;
    app().console.poll();
    app().console.reader_patience = patience;
    CHECK(read_file("server.log").find("dropped an attached session that stopped reading") != std::string::npos);
    send_text(fine, "who\n");
    CHECK(has(collect(fine, "connection(s)."), "0 connection(s)."));

    app().console.finish();
    app().log.set_echo(before);
    close(deaf);
    close(fine);
}
