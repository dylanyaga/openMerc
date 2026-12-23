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
 * server.conf parsing (config.cpp) and the log (log.cpp, xlog/chlog/plog in serve.cpp).
 */
#include <unistd.h>

#include "testutil.h"

#include "core/server.h"
#include "fixture.h"
#include "net/connection.h"
#include "app/app.h"
#include "app/game_log.h"

TEST_CASE("config: key = value lines, comments, defaults")
{
    TempDir d;
    Cwd here(d.path);

    write_file("server.conf", "# a comment\n"
                              "\n"
                              "export_dir = /tmp/export   # trailing comment\n"
                              "  spaced   =   value with spaces  \n"
                              "empty =\n");
    CHECK(app().config.load("server.conf") == 0);
    CHECK(std::string(app().config.get("export_dir", "x")) == "/tmp/export");
    CHECK(std::string(app().config.get("spaced", "x")) == "value with spaces");
    CHECK(std::string(app().config.get("empty", "x")) == "");
    CHECK(std::string(app().config.get("missing", "fallback")) == "fallback");
}

TEST_CASE("config: bad lines are reported, good ones still read")
{
    TempDir d;
    Cwd here(d.path);

    write_file("server.conf", "good = 1\nthis line has no equals sign\n= no key\nalso_good = 2\n");
    CHECK(app().config.load("server.conf") == -1);
    CHECK(std::string(app().config.get("good", "")) == "1");
    CHECK(std::string(app().config.get("also_good", "")) == "2");
}

TEST_CASE("config: no file means defaults; reload replaces old settings")
{
    TempDir d;
    Cwd here(d.path);

    write_file("server.conf", "a = 1\n");
    REQUIRE(app().config.load("server.conf") == 0);
    CHECK(std::string(app().config.get("a", "")) == "1");
    fs::remove("server.conf");
    CHECK(app().config.load("server.conf") == 0);
    CHECK(std::string(app().config.get("a", "gone")) == "gone");
    CHECK(app().config.load_quiet() == 0);
}

TEST_CASE("config: duplicate keys, '#' inside a value, what the load logs")
{
    TempDir d;
    Cwd here(d.path);

    write_file("server.conf", "k = first\n"
                              "k = second\n"
                              "url = http://x/#frag\n"
                              "tabbed\t=\tv\t\r\n"
                              "x=y=z\n"
                              "no equals\n");
    std::string out = logged([] { CHECK(app().config.load("server.conf") == -1); });
    CHECK(std::string(app().config.get("k", "")) == "second");      /* the last one wins */
    CHECK(std::string(app().config.get("url", "")) == "http://x/"); /* '#' starts a comment anywhere */
    CHECK(std::string(app().config.get("tabbed", "")) == "v");
    CHECK(std::string(app().config.get("x", "")) == "y=z"); /* split at the first '=' */
    CHECK(out.find("server.conf:6: expected \"key = value\"") != std::string::npos);
    CHECK(out.find("Read 4 setting(s) from server.conf") != std::string::npos);

    /* the quiet load: errors only */
    out = logged([] { CHECK(app().config.load_quiet() == -1); });
    CHECK(out.find("server.conf:6:") != std::string::npos);
    CHECK(out.find("Read ") == std::string::npos);
    CHECK(std::string(app().config.get("k", "")) == "second");

    fs::remove("server.conf");
    out = logged([] { CHECK(app().config.load("server.conf") == 0); });
    CHECK(out.find("No server.conf, using the default settings") != std::string::npos);
    out = logged([] { CHECK(app().config.load_quiet() == 0); });
    CHECK(out.find("No server.conf") == std::string::npos);

    /* unreadable: an error, the old settings are gone */
    write_file("server.conf", "k = 1\n");
    REQUIRE(app().config.load("server.conf") == 0);
    write_file("locked.conf", "k = 2\n");
    fs::permissions("locked.conf", fs::perms::none);
    if (getuid() != 0) {
        out = logged([] { CHECK(app().config.load("locked.conf") == -1); });
        CHECK(out.find("Cannot read locked.conf: Permission denied") != std::string::npos);
        CHECK(std::string(app().config.get("k", "gone")) == "gone");
    }
    /* a directory opens and reads as nothing: no settings, no error */
    REQUIRE(app().config.load("server.conf") == 0);
    fs::create_directory("dir.conf");
    out = logged([] { CHECK(app().config.load("dir.conf") == 0); });
    CHECK(out.find("Read 0 setting(s) from dir.conf") != std::string::npos);
    CHECK(std::string(app().config.get("k", "gone")) == "gone");
    out = logged([] { CHECK(app().config.load("missing/x.conf") == 0); }); /* ENOENT: defaults */
}

TEST_CASE("config: a setting that must be a number and isn't is reported and falls back to its default")
{
    TempDir d;
    Cwd here(d.path);

    write_file("server.conf", "web_port = 80x\nlog_keep = 3\nlog_max_mb = 1.5\ncheckpoint_minutes =\n"
                              "snapshot_seconds = 99999999999\nconsole_warnings = 0\nlog_max_mb2 = z\n");
    std::string out = logged([] { CHECK(app().config.load("server.conf") == -1); });
    CHECK(out.find("server.conf: web_port = \"80x\" is not a whole number, using the default") != std::string::npos);
    CHECK(out.find("checkpoint_minutes = \"\" is not a whole number") != std::string::npos);
    CHECK(out.find("snapshot_seconds = \"99999999999\" is not a whole number") != std::string::npos);
    CHECK(out.find("log_keep") == std::string::npos);
    CHECK(out.find("log_max_mb") == std::string::npos);
    CHECK(app().config.get_int("web_port", 8080) == 8080); /* never 0 */
    CHECK(app().config.get_int("checkpoint_minutes", 15) == 15);
    CHECK(app().config.get_int("snapshot_seconds", 10) == 10);
    CHECK(app().config.get_int("log_keep", 5) == 3);
    CHECK(app().config.get_int("console_warnings", 1) == 0);
    CHECK(app().config.get_int("not_set", 7) == 7);
    CHECK(app().config.get_double("log_max_mb", 50) == 1.5);
    CHECK(app().config.get_double("log_max_mb2", 50) == 50);

    write_file("server.conf", "log_max_mb = lots\n");
    out = logged([] { CHECK(app().config.load("server.conf") == -1); });
    CHECK(out.find("log_max_mb = \"lots\" is not a number, using the default") != std::string::npos);
    CHECK(app().config.get_double("log_max_mb", 50) == 50);
}

TEST_CASE("log: which server messages count as console warnings")
{
    CHECK(Log::is_warning("Server too slow"));
    CHECK(Log::is_warning("PANIC: Maxitem reached!"));
    CHECK(Log::is_warning("god_create_item failed in skill_stun"));
    CHECK(Log::is_warning("Unknown look_driver 12"));
    CHECK(Log::is_warning("ERROR: munmap(x) y"));
    CHECK(Log::is_warning("Checkpoint ckpt-x FAILED: No such file"));
    CHECK_FALSE(Log::is_warning("Challenge failed")); /* a wrong login: routine */
    CHECK_FALSE(Log::is_warning("Created new character"));
    CHECK_FALSE(Log::is_warning("Resetting char 7 (Guard)"));
}

LogTo::LogTo(const fs::path &p) : file(p.string())
{
    app().log.open(file.c_str(), false);
}

LogTo::~LogTo()
{
    static std::string back;

    back = (fs::temp_directory_path() / "merc-test-after.log").string();
    app().log.open(back.c_str(), false);
}

TEST_CASE("log: lines are stamped; log_tail returns the last n")
{
    TempDir d;
    LogTo log(d.path / "server.log");

    for (int n = 1; n <= 30; n++) {
        xlog("line %d", n);
    }
    auto last = app().log.tail(3);
    REQUIRE(last.size() == 3);
    CHECK(last[0].find("line 28") != std::string::npos);
    CHECK(last[2].find("line 30") != std::string::npos);
    CHECK(app().log.tail(1000).size() == 30); /* fewer lines than asked: all */
    /* classic stamp: DD.MM.YY HH:MM:SS: */
    CHECK(last[2].size() > 20);
    CHECK(last[2][2] == '.');
    CHECK(last[2][5] == '.');
}

TEST_CASE("log: log_tail across more than one 64 KB block")
{
    TempDir d;
    LogTo log(d.path / "server.log");
    std::string pad(500, 'x');

    for (int n = 1; n <= 400; n++) /* ~200 KB */
    {
        xlog("%d %s", n, pad.c_str());
    }
    auto last = app().log.tail(250);
    REQUIRE(last.size() == 250);
    CHECK(last.front().compare(19, 4, "151 ") == 0);
    CHECK(last.back().compare(19, 4, "400 ") == 0);
}

TEST_CASE("log: iso timestamps")
{
    TempDir d;
    Cwd here(d.path);
    LogTo log(d.path / "server.log");

    write_file("server.conf", "log_time_format = iso\n");
    app().config.load_quiet();
    app().log.configure();
    xlog("iso line");
    auto last = app().log.tail(1);
    REQUIRE(last.size() == 1);
    CHECK(last[0][4] == '-');
    CHECK(last[0][7] == '-');
    CHECK(last[0].find("iso line") != std::string::npos);

    fs::remove("server.conf");
    app().config.load_quiet();
    app().log.configure();
}

TEST_CASE("log: rotation by size keeps log_keep old files")
{
    TempDir d;
    Cwd here(d.path);
    LogTo log(d.path / "server.log");

    write_file("server.conf", "log_max_mb = 0.002\nlog_keep = 2\n"); /* ~2 KB */
    app().config.load_quiet();
    app().log.configure();
    for (int n = 1; n <= 200; n++) {
        xlog("rotation line %03d with some padding to fill it", n);
    }
    CHECK(fs::exists("server.log"));
    CHECK(fs::exists("server.log.1"));
    CHECK(fs::exists("server.log.2"));
    CHECK_FALSE(fs::exists("server.log.3"));
    CHECK(fs::file_size("server.log") < 4096);
    /* the newest lines are in the current file */
    CHECK(read_file("server.log").find("rotation line 200") != std::string::npos);

    fs::remove("server.conf");
    app().config.load_quiet();
    app().log.configure();
}

TEST_CASE("log: SIGHUP reopens the file at the next line")
{
    TempDir d;
    LogTo log(d.path / "server.log");

    xlog("before");
    fs::rename(d.path / "server.log", d.path / "server.log.old"); /* what logrotate does */
    app().log.request_reopen();
    xlog("after");
    CHECK(read_file(d.path / "server.log.old").find("before") != std::string::npos);
    CHECK(read_file(d.path / "server.log").find("after") != std::string::npos);
    CHECK(read_file(d.path / "server.log").find("re-opened") != std::string::npos);
}

namespace {
struct Heard {
    std::string line;
    bool warn;
    LogEcho mode;
};
std::vector<Heard> heard;
} // namespace

TEST_CASE("log: what the listener gets: stamped lines, the warning flag of xlog/chlog/plog, the echo mode")
{
    BlankWorld w;
    LogTo log(w.dir.path / "server.log");
    LogEcho before = app().log.echo();

    CHECK(std::string(app().log.file_name()) == (w.dir.path / "server.log").string());
    heard.clear();
    app().log.set_listener([](const char *line, bool warn, LogEcho mode) { heard.push_back({line, warn, mode}); });
    app().log.set_echo(LogEcho::warnings);
    xlog("plain line");
    xlog("something failed");
    xlog("Console: say this failed");      /* typed text: never a warning */
    world.chars[1].connection = MAXPLAYER; /* one past the last connection: none */
    chlog(1, "PANIC: x");
    chlog(1, "said: everything failed"); /* players' words: only PANIC counts */
    plog(MAXPLAYER - 1, "login failed");
    plog(MAXPLAYER - 1, "fine");
    app().log.set_echo(LogEcho::all);
    xlog("echo all");
    app().log.set_listener(nullptr);
    app().log.set_echo(before);

    REQUIRE(heard.size() == 8);
    const bool warns[] = {false, true, false, true, false, true, false, false};
    for (size_t n = 0; n < heard.size(); n++) {
        CAPTURE(n);
        CHECK(heard[n].warn == warns[n]);
        CHECK(heard[n].line[2] == '.'); /* stamped */
        CHECK(heard[n].mode == (n == 7 ? LogEcho::all : LogEcho::warnings));
    }
    CHECK(heard[0].line.substr(19) == "plain line");
    std::string name = world.chars[1].name;
    CHECK(heard[3].line.find(name + " (1 at ") != std::string::npos);
    CHECK(heard[3].line.find("from 0.0.0.0, ID=0): PANIC: x") != std::string::npos);
    CHECK(heard[5].line.find("*unknown* (0 at 0,0 from ") != std::string::npos);
    CHECK(heard[5].line.find("): login failed") != std::string::npos);
    /* and the file got them all */
    std::string file = read_file(w.dir.path / "server.log");
    CHECK(file.find("plain line") != std::string::npos);
    CHECK(file.find("echo all") != std::string::npos);
}

TEST_CASE("log: echo all without a listener prints to stdout; terminal lines; the lock")
{
    TempDir d;
    LogTo log(d.path / "server.log");
    LogEcho before = app().log.echo();
    bool ran = false;

    std::string out = capture_stdout([] {
        app().log.set_echo(LogEcho::all);
        xlog("to the terminal too");
        app().log.set_echo(LogEcho::none);
        xlog("only the file");
        app().log.terminal_line("terminal only");
    });
    app().log.set_echo(before);
    CHECK(out.find("to the terminal too") != std::string::npos);
    CHECK(out.find("only the file") == std::string::npos);
    CHECK(out.find("terminal only\n") != std::string::npos);
    CHECK(read_file(d.path / "server.log").find("terminal only") == std::string::npos);
    app().log.locked([&] { ran = true; });
    CHECK(ran);
}

TEST_CASE("log: after close, lines go to stderr unstamped; close twice is safe")
{
    TempDir d;
    LogTo log(d.path / "server.log");

    xlog("before close");
    app().log.close();
    std::string err = capture_stderr([] { xlog("after close"); });
    CHECK(err == "after close\n");
    app().log.close();
    err = capture_stderr([] { xlog("after the second close"); });
    CHECK(err == "after the second close\n");
    std::string file = read_file(d.path / "server.log");
    CHECK(file.find("before close") != std::string::npos);
    CHECK(file.find("after close") == std::string::npos);
}
