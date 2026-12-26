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
 * The chat (game/chat.h): the keys that edit the line being typed, the lines
 * typed before it, the completion of words, and the log's scrolling. Also the
 * names of the characters seen (game/known_names.h).
 */
#include "doctest.h"
#include "interface_doubles.h"

#include "platform/keys.h"
#include "game/chat.h"
#include "game/known_names.h"
#include "app/settings.h"

namespace {

/* an open chat line with nothing typed before it */
struct ChatScene {
    WithSocket net;
    Chat &chat = client().chat;
    ChatScene()
    {
        client().settings = Settings{};
        chat = Chat{};
        modern();
        chat.open();
    }
    void type(const char *text)
    {
        for (; *text; text++) {
            chat.type((unsigned char)*text);
        }
    }
    void keys(std::initializer_list<int> vks)
    {
        for (int vk : vks) {
            CHECK(chat.edit_key(vk));
        }
    }
    /* the line with the caret as | */
    std::string line() const
    {
        std::string s(chat.input, (size_t)chat.in_len);

        return s.insert((size_t)chat.cur_pos, "|");
    }
    /* what was said since the last call, "(nothing)" for nothing */
    std::string said()
    {
        const std::string sent = net.sent();

        if (sent.empty()) {
            return "(nothing)";
        }
        REQUIRE(sent.starts_with("say "));
        return sent.substr(4);
    }
    void say(const char *text)
    {
        chat.open();
        type(text);
        chat.send();
    }
};

} // namespace

TEST_CASE("chat line: typing, the arrows, Home and End move the caret within the text")
{
    ChatScene s;

    s.type("helo");
    CHECK(s.line() == "helo|");
    s.keys({VK_LEFT});
    s.type("l");
    CHECK(s.line() == "hell|o");
    s.keys({VK_HOME, VK_LEFT});
    CHECK(s.line() == "|hello");
    s.keys({VK_RIGHT, VK_END, VK_RIGHT}); /* not past the last letter */
    CHECK(s.line() == "hello|");
}

TEST_CASE("chat line: Backspace takes the letter before the caret, Delete the one after it, and neither any other")
{
    ChatScene s;

    s.type("abcd");
    s.keys({VK_DELETE}); /* nothing after the caret */
    CHECK(s.line() == "abcd|");
    s.keys({VK_LEFT, VK_LEFT, VK_DELETE});
    CHECK(s.line() == "ab|d");
    s.keys({VK_BACK});
    CHECK(s.line() == "a|d");
    s.keys({VK_HOME, VK_BACK}); /* nothing before it */
    CHECK(s.line() == "|ad");
    s.keys({VK_DELETE, VK_DELETE, VK_DELETE});
    CHECK(s.line() == "|");
}

TEST_CASE("chat line: a line holds 115 characters, control codes and letters past ASCII are not typed")
{
    ChatScene s;

    s.type(std::string(200, 'x').c_str());
    CHECK(s.chat.in_len == 115);
    s.chat.close();
    s.chat.open();
    for (int c : {7, 31, 128, 228}) {
        s.chat.type(c);
    }
    CHECK(s.line() == "|");
}

TEST_CASE("chat line: its keys do nothing while it is closed, but are its own; other keys are not")
{
    ChatScene s;

    s.type("ab");
    s.chat.chat_open = 0;
    s.keys({VK_BACK, VK_DELETE, VK_HOME, VK_UP, VK_TAB});
    CHECK(s.line() == "ab|");
    for (int vk : {VK_ESCAPE, VK_PRIOR, VK_NEXT, VK_F1, (int)'A'}) {
        CHECK(!s.chat.edit_key(vk));
    }
}

TEST_CASE("chat line: Enter says the line and closes it, an empty one only closes")
{
    ChatScene s;

    s.type("hello");
    s.chat.send();
    CHECK(s.said() == "hello");
    CHECK(s.chat.chat_open == 0);
    CHECK(s.line() == "|");
    s.chat.open();
    s.chat.send();
    CHECK(s.said() == "(nothing)");
    CHECK(s.chat.chat_open == 0);
}

TEST_CASE("chat line: up and down walk through the lines said before, and back to the one being typed")
{
    ChatScene s;

    s.say("first");
    s.say("second");
    s.chat.open();
    s.type("new");
    s.keys({VK_UP});
    CHECK(s.line() == "second|");
    s.keys({VK_UP});
    CHECK(s.line() == "first|");
    s.keys({VK_DOWN, VK_DOWN});
    CHECK(s.line() == "new|");
    s.keys({VK_DOWN}); /* nothing newer */
    CHECK(s.line() == "new|");
    for (int n = 0; n < 40; n++) { /* 19 lines are kept */
        s.keys({VK_UP});
    }
    CHECK(s.chat.hist_nr == 19);
}

TEST_CASE("chat line: Tab completes a word said before, the newest first, and the next one when pressed again")
{
    ChatScene s;

    s.say("meet Tarikos");
    s.say("at Tavern");
    s.chat.open();
    s.type("go to Ta");
    s.keys({VK_TAB});
    CHECK(std::string(s.chat.input, (size_t)s.chat.in_len) == "go to Tavern ");
    s.keys({VK_TAB});
    CHECK(std::string(s.chat.input, (size_t)s.chat.in_len) == "go to Tarikos ");
    s.type("n"); /* a letter goes on after the word */
    CHECK(s.line() == "go to Tarikos n|");
    s.keys({VK_BACK, VK_BACK, VK_BACK, VK_BACK, VK_BACK, VK_BACK, VK_BACK, VK_TAB});
    s.type("!"); /* a sign follows it at once */
    CHECK(s.line() == "go to Tavern!|");
}

TEST_CASE("chat line: past the last word that fits Tab takes the offer back, and begins again")
{
    ChatScene s;
    const auto text = [&s] {
        return std::string(s.chat.input, (size_t)s.chat.in_len);
    };

    s.say("meet Tarikos");
    s.chat.open();
    s.type("go to Ta");
    for (const char *line : {"go to Tarikos ", "go to Ta", "go to Tarikos "}) {
        s.keys({VK_TAB});
        CHECK(text() == line);
    }
    s.keys({VK_DELETE}); /* Delete takes back no more than the offer */
    CHECK(s.line() == "go to Ta|");
}

TEST_CASE("chat line: an offered word is taken once: what is typed next goes where the caret is")
{
    const struct {
        int key;
        const char *line;
    } rows[] = {{VK_LEFT, "go to T!arikos "},
                {VK_RIGHT, "go to Tar!ikos "},
                {VK_HOME, "!go to Tarikos "},
                {VK_END, "go to Tarikos !"},
                {VK_UP, "meet Tarikos!"}};

    for (const auto &row : rows) {
        CAPTURE(row.key);
        ChatScene s;

        s.say("meet Tarikos");
        s.chat.open();
        s.type("go to Ta");
        s.keys({VK_TAB, row.key});
        s.type("!");
        CHECK(std::string(s.chat.input, (size_t)s.chat.in_len) == row.line);
    }
    ChatScene s;

    s.say("meet Tarikos");
    for (const bool said : {true, false}) { /* nor does it reach into the next line */
        s.chat.open();
        s.type("Ta");
        s.keys({VK_TAB});
        if (said) {
            s.chat.send();
        } else {
            s.chat.close();
        }
        s.chat.open();
        s.type("!?");
        CHECK(s.line() == "!?|");
        s.chat.close();
    }
}

TEST_CASE("chat line: Escape among the lines said before begins at the newest again")
{
    ChatScene s;

    s.say("first");
    s.say("second");
    s.chat.open();
    s.keys({VK_UP, VK_UP});
    CHECK(s.line() == "first|");
    s.chat.close();
    s.chat.open();
    s.keys({VK_UP});
    CHECK(s.line() == "second|");
}

TEST_CASE("chat line: Tab offers nothing for no word or an unknown one, Backspace takes an offer back, Enter takes it")
{
    ChatScene s;

    s.say("#weather");
    CHECK(s.said() == "#weather");
    s.chat.open();
    s.keys({VK_TAB}); /* no word before the caret */
    CHECK(s.line() == "|");
    s.type("xyz");
    s.keys({VK_TAB});
    CHECK(s.line() == "xyz|");
    s.keys({VK_BACK, VK_BACK, VK_BACK});
    s.type("#w");
    s.keys({VK_TAB});
    s.keys({VK_BACK}); /* the offer goes, and the letter before the caret */
    CHECK(s.line() == "#|");
    s.keys({VK_TAB});
    s.chat.send();
    CHECK(s.said() == "#weather"); /* without the blank after the word */
}

TEST_CASE("chat line: a word said again moves to the front and is kept once")
{
    ChatScene s;

    s.say("alpha beta");
    s.say("alpha");
    CHECK(std::string(client().settings.words[0]) == "alpha");
    CHECK(std::string(client().settings.words[1]) == "beta");
    CHECK(std::string(client().settings.words[2]) == "");
}

TEST_CASE("chat line: when the list of words is full, the one said longest ago makes room")
{
    ChatScene s;
    auto &words = client().settings.words;

    for (int n = 0; n < MWORD; n++) {
        snprintf(words[n], sizeof words[n], "%c%c%c", 'a' + n / 676, 'a' + n / 26 % 26, 'a' + n % 26);
    }
    const std::string last_but_one = words[MWORD - 2];
    s.say("Fresh");
    CHECK(std::string(words[0]) == "Fresh");
    CHECK(std::string(words[1]) == "aaa");
    CHECK(std::string(words[MWORD - 1]) == last_but_one);
    s.say(last_but_one.c_str()); /* the last of the list is known too: nothing else is lost */
    CHECK(std::string(words[0]) == last_but_one);
    CHECK(std::string(words[1]) == "Fresh");
}

TEST_CASE("chat line: Escape forgets the line and shows the log's newest lines")
{
    ChatScene s;

    s.type("half a li");
    s.chat.logstart = 5;
    s.chat.logtimer = 100;
    s.chat.close();
    CHECK(s.line() == "|");
    CHECK(s.chat.chat_open == 0);
    CHECK(s.chat.logstart == 0);
    CHECK(s.chat.logtimer == 0);
}

TEST_CASE("chat log: the newest entry comes first, the oldest falls out, an empty one is none")
{
    ChatScene s;

    s.chat.add("one", 1);
    s.chat.add("", 2);
    xlog(3, "two %d", 2);
    CHECK(std::string(s.chat.logtext[0]) == "two 2");
    CHECK((int)s.chat.logfont[0] == 3);
    CHECK(std::string(s.chat.logtext[1]) == "one");
    CHECK((int)s.chat.logfont[1] == 1);
    for (int n = 0; n < XLL - 2; n++) {
        s.chat.add("more", 0);
    }
    CHECK(std::string(s.chat.logtext[XLL - 1]) == "one");
    s.chat.add("more", 0);
    CHECK(std::string(s.chat.logtext[XLL - 1]) == "two 2");
    s.chat.add(std::string(2000, 'y').c_str(), 0); /* longer than an entry */
    CHECK(strlen(s.chat.logtext[0]) == UI_LOG_WIDTH - 1);
}

TEST_CASE("chat log: it scrolls back to its oldest line and forward to its newest")
{
    ChatScene s;

    for (int n = 0; n < 100; n++) {
        s.chat.add("line", 0);
    }
    const int most = 100 - client().layout.log_lines;
    REQUIRE(most > 20);
    s.chat.scroll(3);
    CHECK(s.chat.logstart == 3);
    CHECK(s.chat.logtimer == 30 * TICKS);
    s.chat.scroll(1000);
    CHECK(s.chat.logstart == most);
    s.chat.scroll(-1000);
    CHECK(s.chat.logstart == 0);
}

TEST_CASE("chat log: scrolled back, it returns to its newest lines after half a minute")
{
    ChatScene s;

    for (int n = 0; n < 100; n++) {
        s.chat.add("line", 0);
    }
    s.chat.scroll(3);
    for (int n = 0; n < 30 * TICKS; n++) {
        s.chat.tick();
    }
    CHECK(s.chat.logstart == 3);
    s.chat.tick();
    CHECK(s.chat.logstart == 0);
}

TEST_CASE("known names: a name not known is wanted, a number that changes hands is asked for again")
{
    KnownNames names;

    CHECK(names.of(4000) == "");
    CHECK(names.wanted == 4000);
    CHECK(!names.knows(4000));
    names.told(4000, "Joe", 77);
    names.wanted = 0;
    CHECK(names.knows(4000));
    CHECK(names.label(4000, 77, 0, true, true) == "Joe"); /* no health is told: none is shown */
    CHECK(names.wanted == 0);

    CHECK(names.label(4000, 78, 50, true, true) == " 50%"); /* somebody else has the number now */
    CHECK(names.wanted == 4000);
    CHECK(!names.knows(4000));
    CHECK(!names.knows(-1));

    names.told(5, "AVeryLongNameForACharacter", 1);
    CHECK(names.of(5) == "AVeryLongNameFor"); /* 16 letters */
}
