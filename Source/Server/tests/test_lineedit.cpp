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
 * The console line editor (lineedit.cpp), fed keys without a terminal.
 */
#include "testutil.h"

#include "app/lineedit.h"

/* type <keys>, return the lines it produced (Enter = \r) */
static std::vector<std::string> type(LineEditor &e, const std::string &keys, bool *more = nullptr)
{
    std::vector<std::string> lines;
    bool m = true;

    capture_stdout([&] { m = e.feed(keys.data(), keys.size(), lines); });
    if (more) {
        *more = m;
    }
    return lines;
}

static const std::string LEFT = "\x1b[D", RIGHT = "\x1b[C", UP = "\x1b[A", DOWN = "\x1b[B", HOME = "\x1b[H",
                         END = "\x1b[F", DEL = "\x1b[3~";

TEST_CASE("lineedit: typing, Enter, Backspace")
{
    LineEditor e;

    CHECK_FALSE(e.active()); /* no terminal in the test runner */
    CHECK(type(e, "hello\r") == std::vector<std::string>{"hello"});
    CHECK(type(e, "helx\x7flo\r") == std::vector<std::string>{"hello"});
    CHECK(type(e, "heyy\x7f\x7fllo\r") == std::vector<std::string>{"hello"});
    CHECK(type(e, "\x7f\x7f"
                  "x\r") == std::vector<std::string>{"x"}); /* Backspace at 0: nothing */
    CHECK(type(e, "a\rb\r") == std::vector<std::string>{"a", "b"});
    CHECK(type(e, "half").empty()); /* no Enter yet */
    CHECK(type(e, " done\n") == std::vector<std::string>{"half done"});
}

TEST_CASE("lineedit: cursor movement and editing keys")
{
    LineEditor e;

    CHECK(type(e, "ac" + LEFT + "b\r") == std::vector<std::string>{"abc"});
    CHECK(type(e, "bc" + HOME + "a" + END + "d\r") == std::vector<std::string>{"abcd"});
    CHECK(type(e, "bc\x01"
                  "a\x05"
                  "d\r") == std::vector<std::string>{"abcd"}); /* Ctrl+A/E */
    CHECK(type(e, "abc" + LEFT + LEFT + DEL + "\r") == std::vector<std::string>{"ac"});
    CHECK(type(e, "abc" + LEFT + RIGHT + RIGHT + "d\r") == std::vector<std::string>{"abcd"});
    CHECK(type(e, "one two\x15three\r") == std::vector<std::string>{"three"});                       /* Ctrl+U */
    CHECK(type(e, "keep cut" + LEFT + LEFT + LEFT + "\x0b\r") == std::vector<std::string>{"keep "}); /* Ctrl+K */
    CHECK(type(e, "say hello  \x17world\r") == std::vector<std::string>{"say world"});               /* Ctrl+W */
    CHECK(type(e, "ab\x02\x02"
                  "c\x06\x06"
                  "d\r") == std::vector<std::string>{"cabd"}); /* Ctrl+B/F */
}

TEST_CASE("lineedit: history, without repeats or trailing spaces")
{
    LineEditor e;

    type(e, "first\rsecond\rsecond\rthird  \r");
    CHECK(type(e, UP + "\r") == std::vector<std::string>{"third"});
    CHECK(type(e, UP + UP + "\r") == std::vector<std::string>{"second"});
    CHECK(type(e, UP + UP + UP + UP + "\r") == std::vector<std::string>{"first"}); /* "second" once */
    CHECK(type(e, UP + UP + UP + UP + UP + UP + UP + "\r") ==
          std::vector<std::string>{"first"});                                        /* stops at the oldest */
    CHECK(type(e, "draft" + UP + DOWN + "\r") == std::vector<std::string>{"draft"}); /* back to the line being typed */
    CHECK(type(e, "\x10\r") == std::vector<std::string>{"draft"});                   /* Ctrl+P */
}

TEST_CASE("lineedit: history file")
{
    TempDir d;
    std::string file = (d.path / "console_history").string();

    {
        LineEditor e;

        e.load_history(file);
        type(e, "who\rstats\r");
    }
    CHECK(read_file(file) == "who\nstats\n");
    CHECK((fs::status(file).permissions() & fs::perms::others_read) == fs::perms::none);

    LineEditor again;
    again.load_history(file);
    CHECK(type(again, UP + UP + "\r") == std::vector<std::string>{"who"});
}

TEST_CASE("lineedit: Tab completion")
{
    LineEditor e;

    e.set_completer([](const std::string &line) {
        std::vector<std::string> all = {"shutdown", "stats", "save", "say"}, out;

        for (const std::string &c : all) {
            if (c.compare(0, line.size(), line) == 0) {
                out.push_back(c);
            }
        }
        return out;
    });
    CHECK(type(e, "sh\t\r") == std::vector<std::string>{"shutdown "}); /* one match: completed */
    CHECK(type(e, "sa\tv\r") == std::vector<std::string>{"sav"});      /* several: their common "sa" */
    CHECK(type(e, "x\t\r") == std::vector<std::string>{"x"});          /* none: unchanged */
}

TEST_CASE("lineedit: Ctrl+D ends input only on an empty line")
{
    LineEditor e;
    bool more = true;

    CHECK(type(e, "ab" + LEFT + "\x04\r", &more) == std::vector<std::string>{"a"}); /* deletes under the cursor */
    CHECK(more);
    type(e, "\x04", &more);
    CHECK_FALSE(more);
}
