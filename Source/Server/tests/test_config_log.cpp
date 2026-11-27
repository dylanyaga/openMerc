/*
 * server.conf parsing (config.cpp) and the log (serve.cpp log_*).
 */
#include <unistd.h>

#include "testutil.h"

#include "core/server.h"
#include "app/app.h"
#include "app/logfile.h"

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

TEST_CASE("log: which server messages count as console warnings")
{
    CHECK(log_is_warning("Server too slow"));
    CHECK(log_is_warning("PANIC: Maxitem reached!"));
    CHECK(log_is_warning("god_create_item failed in skill_stun"));
    CHECK(log_is_warning("Unknown look_driver 12"));
    CHECK(log_is_warning("ERROR: munmap(x) y"));
    CHECK(log_is_warning("Checkpoint ckpt-x FAILED: No such file"));
    CHECK_FALSE(log_is_warning("Challenge failed")); /* a wrong login: routine */
    CHECK_FALSE(log_is_warning("Created new character"));
    CHECK_FALSE(log_is_warning("Resetting char 7 (Guard)"));
}

/* the log file is a static of serve.cpp: point it at <file> for a test,
   then back at the test runner's log */
struct LogTo {
    std::string file;

    explicit LogTo(const fs::path &p) : file(p.string())
    {
        log_open(file.c_str(), false);
    }
    ~LogTo()
    {
        static std::string back;

        back = (fs::temp_directory_path() / "merc-test-after.log").string();
        log_open(back.c_str(), false);
    }
};

TEST_CASE("log: lines are stamped; log_tail returns the last n")
{
    TempDir d;
    LogTo log(d.path / "server.log");

    for (int n = 1; n <= 30; n++) {
        xlog("line %d", n);
    }
    auto last = log_tail(3);
    REQUIRE(last.size() == 3);
    CHECK(last[0].find("line 28") != std::string::npos);
    CHECK(last[2].find("line 30") != std::string::npos);
    CHECK(log_tail(1000).size() == 30); /* fewer lines than asked: all */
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
    auto last = log_tail(250);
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
    log_configure();
    xlog("iso line");
    auto last = log_tail(1);
    REQUIRE(last.size() == 1);
    CHECK(last[0][4] == '-');
    CHECK(last[0][7] == '-');
    CHECK(last[0].find("iso line") != std::string::npos);

    fs::remove("server.conf");
    app().config.load_quiet();
    log_configure();
}

TEST_CASE("log: rotation by size keeps log_keep old files")
{
    TempDir d;
    Cwd here(d.path);
    LogTo log(d.path / "server.log");

    write_file("server.conf", "log_max_mb = 0.002\nlog_keep = 2\n"); /* ~2 KB */
    app().config.load_quiet();
    log_configure();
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
    log_configure();
}

TEST_CASE("log: SIGHUP reopens the file at the next line")
{
    TempDir d;
    LogTo log(d.path / "server.log");

    xlog("before");
    fs::rename(d.path / "server.log", d.path / "server.log.old"); /* what logrotate does */
    log_reopen_request();
    xlog("after");
    CHECK(read_file(d.path / "server.log.old").find("before") != std::string::npos);
    CHECK(read_file(d.path / "server.log").find("after") != std::string::npos);
    CHECK(read_file(d.path / "server.log").find("re-opened") != std::string::npos);
}
