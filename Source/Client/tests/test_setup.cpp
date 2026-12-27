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
 * The setup screen (app/setup_screen.h): typing, choosing, its buttons and
 * questions, accounts in .moa files, and the races (app/races.h).
 */
#include "doctest.h"
#include "interface_doubles.h"
#include "known_sprites.h"
#include "null_platform.h"
#include "temp_folder.h"

#include <filesystem>
#include <functional>
#include <set>
#include <unistd.h>

#include "platform/keys.h"
#include "app/races.h"
#include "app/setup_screen.h"

namespace fs = std::filesystem;

namespace {

/* hands the screen one scripted event at a time, as the window would; when the script is over the window is closed */
struct ScriptPlatform : NullPlatform {
    std::vector<std::function<void()>> script;
    size_t at = 0;
    bool shift = false;
    std::string file;               /* what the file dialogs answer, "" = cancelled */
    std::string asked;              /* the name the save dialog was offered */
    std::vector<bool> dialogs;      /* the file dialogs opened: to save or not */
    std::string page;               /* the last page opened */
    std::vector<std::string> boxes; /* the system's own boxes */
    int connects = 0;               /* connect threads started */
    unsigned now = 0;               /* (no caret: it blinks in the second half of a second) */

    int pump_events(void) override
    {
        if (at < script.size()) {
            script[at++]();
        } else if (app().setup_screen.active()) {
            current_screen().close_request();
        }
        return 0;
    }
    int key_down(int vk) override
    {
        return vk == VK_SHIFT && shift;
    }
    unsigned int ticks_ms(void) override
    {
        return now;
    }
    int file_dialog(int save, char *name, int len) override
    {
        dialogs.push_back(save == 1);
        if (save) {
            asked = name;
        }
        snprintf(name, (size_t)len, "%s", file.c_str());
        return !file.empty();
    }
    void open_url(const char *url) override
    {
        page = url;
    }
    void message(const char *title, const char *text, int) override
    {
        boxes.push_back(std::string(title) + ": " + text);
    }
    int thread_start(void (*)(void *), void *, int) override
    {
        connects++;
        return 0;
    }
};

/* a new account in a folder of its own */
struct SetupScene {
    TempFolder folder;
    ScriptPlatform os;
    Platform *old_platform = app().platform;
    WithRenderer rr;
    SetupScreen &screen = app().setup_screen;
    key &okey = client().settings.okey;

    SetupScene()
    {
        app().platform = &os;
        app().quit = 0;
        client().settings = Settings{};
        strcpy(okey.name, "New Account");
        client().login = Login{};
        client().net = Connection{};
    }
    ~SetupScene()
    {
        app().platform = old_platform;
        app().quit = 0;
        client().settings = Settings{};
    }
    void then(std::function<void()> f)
    {
        os.script.push_back(std::move(f));
    }
    void type(const std::string &text)
    {
        then([text] {
            for (char c : text) {
                current_screen().character(c);
            }
        });
    }
    void press(int vk)
    {
        then([vk] { current_screen().key_down(vk); });
    }
    void click(int x, int y)
    {
        then([x, y] {
            current_screen().mouse(x, y, MS_LB_DOWN);
            current_screen().mouse(x, y, MS_LB_UP);
        });
    }
    void click(SetupButton b)
    {
        click(setup_buttons[b].at.x + 10, setup_buttons[b].at.y + 5);
    }
    void click(SetupGroup group, int value)
    {
        for (const SetupChoice &c : setup_choices) {
            if (c.group == group && c.value == value) {
                click(c.x + 20, c.y + 4);
            }
        }
    }
    /* what the screen shows is asked while it is shown */
    void check(std::function<void()> f)
    {
        then(std::move(f));
    }
    void run()
    {
        screen.run();
        CHECK(os.at == os.script.size()); /* all of it was played */
        CHECK(!screen.active());
    }
    bool shown(const std::string &text)
    {
        rr.texts.clear();
        draw_setup(screen);
        for (const std::string &t : rr.texts) {
            if (t.substr(t.find(' ') + 1) == text) {
                return true;
            }
        }
        return false;
    }
};

} // namespace

/* ---- the fields ---- */

TEST_CASE("setup screen: the three fields are typed into in turn, Tab goes on and Shift+Tab back")
{
    SetupScene s;

    s.type("Tester");
    s.press(VK_BACK);
    s.press(VK_TAB);
    s.type("secret");
    s.press(VK_TAB);
    s.type("A test.");
    s.then([&] { s.os.shift = true; });
    s.press(VK_TAB);
    s.type("!");
    s.check([&] {
        CHECK(s.screen.focus() == FIELD_PASSWORD);
        CHECK(s.shown("Teste"));
        CHECK(s.shown("*******")); /* never the password itself */
        CHECK(!s.shown("secret!"));
    });
    s.run();
    CHECK(std::string(client().settings.pdata.cname) == "Teste");
    CHECK(std::string(client().login.passwd) == "secret!");
    CHECK(std::string(client().settings.pdata.desc) == "A test.");
    CHECK(client().settings.pdata.changed == 1); /* the server is to be told */
}

TEST_CASE("setup screen: a field takes only as much as fits it, and no control codes")
{
    SetupScene s;

    s.type(std::string(60, 'n') + "\t\x7f");
    s.click(setup_fields[FIELD_PASSWORD].at.x + 5, setup_fields[FIELD_PASSWORD].at.y + 5);
    s.type(std::string(60, 'p'));
    s.run();
    CHECK(strlen(client().settings.pdata.cname) == 38);
    CHECK(strlen(client().login.passwd) == 14);
}

TEST_CASE("setup screen: the password alone is no change the server is told of")
{
    SetupScene s;

    s.press(VK_TAB);
    s.type("secret");
    s.press(VK_BACK);
    s.run();
    CHECK(client().settings.pdata.changed == 0);
}

TEST_CASE("setup screen: a name the server has taken cannot be changed, whichever way one tries")
{
    SetupScene s;

    s.okey.usnr = 2515;
    strcpy(s.okey.name, "Jokester");
    strcpy(client().settings.pdata.cname, "jokester");
    s.type("x"); /* goes to the password */
    s.click(setup_fields[FIELD_NAME].at.x + 5, setup_fields[FIELD_NAME].at.y + 5);
    s.type("y");
    s.press(VK_TAB);
    s.press(VK_TAB); /* past the name */
    s.type("z");
    s.run();
    CHECK(std::string(client().settings.pdata.cname) == "jokester");
    CHECK(std::string(client().login.passwd) == "xyz");
}

TEST_CASE("setup screen: an empty name of an old account shows the character's as a hint")
{
    SetupScene s;

    s.okey.usnr = 2515;
    strcpy(s.okey.name, "Relrune");
    s.check([&] {
        int hints = 0;
        s.rr.texts.clear();
        draw_setup(s.screen);
        for (const std::string &t : s.rr.texts) {
            hints += t == std::to_string(setup_fields[FIELD_NAME].at.x + 4) + "," +
                                  std::to_string(setup_fields[FIELD_NAME].at.y + 4) + ",3 Relrune";
        }
        CHECK(hints == 1);
    });
    s.run();
    CHECK(client().settings.pdata.cname[0] == 0); /* it is only shown */
}

TEST_CASE("setup screen: when the Name field is final")
{
    CHECK(name_is_final("Jokester", "Jokester", 2515));
    CHECK(name_is_final("jokester", "Jokester", 2515)); /* the server re-capitalises */
    CHECK_FALSE(name_is_final("Joke", "Jokester", 2515));
    CHECK_FALSE(name_is_final("Jokesters", "Jokester", 2515));
    CHECK_FALSE(name_is_final("", "Jokester", 2515));        /* nothing typed */
    CHECK_FALSE(name_is_final("Jokester", "Jokester", 0));   /* new account */
    CHECK_FALSE(name_is_final("Relrune", "Jokester", 2515)); /* rejected or server-made */
}

/* ---- the choices ---- */

TEST_CASE("setup screen: a new character's race and gender are chosen, an earned race is not")
{
    SetupScene s;

    s.click(GROUP_RACE, 3);
    s.click(GROUP_SEX, 2);
    s.click(GROUP_RACE, 5); /* Arch-Templar */
    s.check([&] {
        CHECK(s.shown("(o) Harakim"));
        CHECK(s.shown("( ) Arch-Templar"));
        CHECK(s.shown("(o) Female"));
    });
    s.run();
    CHECK(client().login.race == 3);
    CHECK(client().login.sex == 2);
}

TEST_CASE("setup screen: an old character's race and gender are the ones the server told, and stay")
{
    SetupScene s;

    s.okey.usnr = 2515;
    s.okey.race = 549; /* Arch-Templar, female */
    s.click(GROUP_RACE, 1);
    s.click(GROUP_SEX, 1);
    s.check([&] {
        CHECK(s.shown("(o) Arch-Templar"));
        CHECK(s.shown("(o) Female"));
    });
    s.run();
    CHECK(client().login.race == 5);
    CHECK(client().login.sex == 2);
}

TEST_CASE("setup screen: the sound is a switch, kept when the screen is left")
{
    SetupScene s;

    REQUIRE(client().settings.dosound == 1);
    s.click(GROUP_SOUND, 0);
    s.check([&] {
        CHECK(s.shown("[ ] Sound Effects"));
        CHECK_FALSE(s.shown("Shadows")); /* always on */
    });
    s.click(GROUP_SOUND, 0);
    s.check([&] { CHECK(s.shown("[x] Sound Effects")); });
    s.click(GROUP_SOUND, 0);
    s.run();
    CHECK(client().settings.dosound == 0);
    CHECK(fs::exists("merc.toml"));
}

TEST_CASE("setup screen: a click on a field moves there, and its caret blinks twice in two seconds")
{
    SetupScene s;
    auto caret = [&](unsigned now) {
        s.os.now = now;
        return s.shown("abc_");
    };

    s.click(setup_fields[FIELD_PASSWORD].at.x + 5, setup_fields[FIELD_PASSWORD].at.y + 5);
    s.type("abc");
    s.check([&] {
        CHECK(s.screen.focus() == FIELD_PASSWORD);
        CHECK(std::string(client().login.passwd) == "abc");
        CHECK(s.shown("***"));
    });
    s.click(setup_fields[FIELD_NAME].at.x + 5, setup_fields[FIELD_NAME].at.y + 5);
    s.type("abc");
    s.check([&] {
        CHECK(!caret(0));
        CHECK(caret(500));
        CHECK(!caret(1000));
        CHECK(caret(1700));
    });
    s.run();
}

/* ---- the buttons ---- */

TEST_CASE("setup screen: a button acts where it is released, not when the mouse has left it")
{
    SetupScene s;
    const ui_rect news = setup_buttons[BUTTON_NEWS].at;

    s.then([news] {
        current_screen().mouse(news.x + 5, news.y + 5, MS_LB_DOWN);
        current_screen().mouse(news.x + 5, news.y + 50, MS_LB_UP);
    });
    s.then([news] { current_screen().mouse(news.x + 5, news.y + 5, MS_LB_UP); }); /* it was not pressed any more */
    s.check([&] { CHECK(s.os.page == ""); });
    s.click(BUTTON_NEWS);
    s.check([&] { CHECK(s.os.page.find("NEWS") != std::string::npos); });
    s.click(BUTTON_HELP);
    s.check([&] { CHECK(s.os.page.find("HELP") != std::string::npos); });
    s.run();
}

TEST_CASE("setup screen: Quit, Escape and the window's close button leave the program with the settings saved")
{
    for (int way = 0; way < 3; way++) {
        SetupScene s;

        if (way == 0) {
            s.click(BUTTON_QUIT);
        } else if (way == 1) {
            s.press(VK_ESCAPE);
        }
        if (way < 2) { /* else the script's end closes the window */
            s.then([] { FAIL("the screen is still there"); });
        }
        s.screen.run();
        CHECK(app().quit == 1);
        CHECK(fs::exists("merc.toml"));
    }
}

TEST_CASE("setup screen: Enter and Start connect once in the background, the screen stays until the login is done")
{
    SetupScene s;

    client().login.race = 3;
    s.click(GROUP_RACE, 3);
    s.click(GROUP_SEX, 1);
    s.type("\r");
    s.check([&] {
        CHECK(s.os.connects == 1);
        CHECK(fs::exists("merc.toml"));
        CHECK(client().login.race_template == 4); /* Harakim, male */
        client().net.status = 1;                  /* the thread is at it */
    });
    s.click(BUTTON_START);
    s.check([&] {
        CHECK(s.os.connects == 1);
        CHECK(s.screen.active());
        client().net.status = 0; /* it failed: once more, with the race still chosen */
        CHECK(client().login.race == 3);
    });
    s.click(BUTTON_START);
    s.check([&] {
        CHECK(s.os.connects == 2);
        CHECK(client().login.race_template == 4);
        client().net.accepted.server_version = 0x020e07;
        client().net.accepted.tick_cycle = 6;
        s.screen.set_logged_in();
    });
    s.run();
    CHECK(app().quit == 0);
    CHECK(client().net.ser_ver == 0x020e07); /* the game has begun with what the server told */
    CHECK(client().world.ctick == 5);
}

TEST_CASE("setup screen: what is not chosen is drawn by lot among what the server takes")
{
    SetupScene s;

    std::set<int> drawn;

    for (int n = 0; n < 200; n++) {
        client().login = Login{};
        s.screen.start();
        const int t = client().login.race_template;
        bool known = false;
        for (int race = 1; race <= 4; race++) {
            known = known || t == race_template(race, 1) || t == race_template(race, 2);
        }
        CHECK(known);
        CHECK(client().login.race == 0); /* the screen goes on showing that nothing is chosen */
        drawn.insert(t);
    }
    CHECK(drawn.size() == 8); /* four races, two genders: each comes up */
}

TEST_CASE("setup screen: the status and the server's message are shown, an error in red, long lines cut")
{
    SetupScene s;

    s.check([&] {
        s.screen.set_status("STATUS: Connecting to server");
        s.screen.set_motd(("First line\n" + std::string(100, 'm') + "!").c_str());
    });
    s.check([&] {
        CHECK(s.shown("STATUS: Connecting to server"));
        CHECK(s.shown("First line"));
        CHECK(s.shown(std::string(88, 'm')));
        CHECK(s.shown(std::string(12, 'm') + "!"));
        s.screen.set_status("STATUS: ERROR: Server unknown");
        s.shown("");
        int red = 0;
        for (const std::string &t : s.rr.texts) {
            red += t.find(",0 STATUS: ERROR") != std::string::npos;
        }
        CHECK(red == 1);
    });
    s.run();
}

/* ---- the questions ---- */

TEST_CASE("setup screen: a new account needs two yeses, and forgets the old key and name")
{
    SetupScene s;
    auto old_account = [&] {
        s.okey.usnr = 9;
        s.okey.pass1 = 8;
        s.okey.pass2 = 7;
        strcpy(s.okey.name, "Joe");
        strcpy(client().settings.pdata.cname, "Joe");
    };

    old_account();
    s.click(BUTTON_NEW); /* the question waits for its own events: they are the next ones */
    s.press(VK_ESCAPE);
    s.check([&] {
        CHECK_FALSE(s.shown("Are you sure?"));
        CHECK(s.okey.usnr == 9);
    });
    s.click(BUTTON_NEW);
    s.type("y");
    s.type("n");
    s.check([&] { CHECK(s.okey.usnr == 9); });
    s.click(BUTTON_NEW);
    s.type("y");
    s.type("y");
    s.check([&] {
        CHECK(s.okey.usnr == 0);
        CHECK(s.okey.pass1 == 0);
        CHECK(s.okey.pass2 == 0);
        CHECK(std::string(s.okey.name) == "New Account");
        CHECK(client().settings.pdata.cname[0] == 0);
    });
    s.run();
}

TEST_CASE("setup dialog: Enter presses the marked button, Tab and the arrows mark the other, clicks press them")
{
    SetupDialog d;

    d.open("Title", "Question?", true, false);
    CHECK(d.answer == -1);
    d.character(VK_RETURN);
    CHECK(d.answer == 1);
    for (int vk : {VK_TAB, VK_LEFT, VK_RIGHT}) {
        d.open("Title", "Question?", true, false);
        d.key(vk);
        d.character(' ');
        CHECK(d.answer == 0);
    }
    d.open("Title", "Question?", true, false);
    d.mouse(d.no.x + 5, d.no.y + 5, MS_LB_DOWN);
    d.mouse(d.yes.x + 5, d.yes.y + 5, MS_LB_UP); /* released over the other one */
    d.mouse(d.no.x + 5, d.no.y + 5, MS_LB_UP);   /* and then over the first: it is not pressed any more */
    CHECK(d.answer == -1);
    d.mouse(d.no.x + 5, d.no.y + 5, MS_LB_DOWN);
    d.mouse(d.no.x + 5, d.no.y + 5, MS_LB_UP);
    CHECK(d.answer == 0);
    CHECK(d.yes.x + d.yes.w < d.no.x); /* side by side, both in the box */
    CHECK(d.yes.x > d.box.x);
    CHECK(d.no.x + d.no.w < d.box.x + d.box.w);
    d.open("Title", "Question?", true, false);
    d.key(VK_ESCAPE);
    CHECK(d.answer == 0);

    d.open("Title", "A message.", false, true); /* only OK */
    CHECK(d.title == "Title");
    CHECK(d.error);
    CHECK(d.yes.x + d.yes.w / 2 == MODEX / 2);
    d.key(VK_TAB);
    d.character('n');
    CHECK(d.answer == -1);
    d.character(VK_RETURN);
    CHECK(d.answer == 1);
}

TEST_CASE("setup dialog: its text is broken at spaces, its box is as high as the lines need")
{
    SetupDialog d;
    const std::string word(20, 'w'), line = word + " " + word + " " + word;
    static_assert(SetupDialog::COLUMNS == 63);

    d.open("T", (line + " " + word + "\n\nEnd\n\n").c_str(), false, false);
    REQUIRE(d.lines.size() == 4);
    CHECK(d.lines[0] == line);
    CHECK(d.lines[1] == word);
    CHECK(d.lines[2] == "");
    CHECK(d.lines[3] == "End");
    const int high = d.box.h;
    d.open("T", "End", false, false);
    CHECK(high - d.box.h == 3 * 11);
    CHECK(std::abs(d.box.y + d.box.h / 2 - MODEY / 2) <= 1);      /* in the middle */
    d.open("T", std::string(63 * 20, 'x').c_str(), false, false); /* no space at all, and too long */
    CHECK(d.lines.size() == (size_t)SetupDialog::MOST_LINES);
    CHECK(d.lines[0].size() == 63);
}

/* ---- accounts ---- */

TEST_CASE("setup screen: Save writes an account and says so, Load brings it back after a question")
{
    SetupScene s;

    s.okey.usnr = 77;
    s.okey.race = 3;
    strcpy(s.okey.name, "Joe");
    strcpy(client().settings.pdata.cname, "Joe");
    client().settings.pdata.xbutton[3].skill_nr = 12;
    s.os.file = "test.moa";
    s.click(BUTTON_SAVE);
    s.check([&] {
        CHECK(s.shown("Saved as \"test.moa\"."));
        CHECK(s.os.asked == "Joe.moa");
        CHECK(fs::file_size("test.moa") == sizeof(struct key) + sizeof(struct pdata));
    });
    s.type("\r"); /* OK */
    s.then([&] {
        client().settings.pdata.cname[0] = 0;
        client().settings.pdata.xbutton[3].skill_nr = -1;
        client().login.race = 4;
        s.okey.usnr = 5;
    });
    s.click(BUTTON_LOAD);
    s.type("n"); /* thought better of it */
    s.check([&] { CHECK(s.okey.usnr == 5); });
    s.click(BUTTON_LOAD);
    s.type("y");
    s.check([&] {
        CHECK(s.okey.usnr == 77);
        CHECK(std::string(client().settings.pdata.cname) == "Joe");
        const int skill = client().settings.pdata.xbutton[3].skill_nr;
        CHECK(skill == 12);
        CHECK(client().login.race == 1); /* template 3: Templar */
        CHECK(client().settings.pdata.changed == 1);
    });
    s.run();
    CHECK(s.os.dialogs == std::vector<bool>{true, false, false}); /* one to save, two to load */
}

TEST_CASE("setup screen: a file that is missing or no account is said, and changes nothing")
{
    SetupScene s;

    s.okey.usnr = 5;
    s.os.file = "missing.moa";
    s.click(BUTTON_LOAD);
    s.type("y");
    s.check([&] { CHECK(s.shown("Could not open file \"missing.moa\".")); });
    s.type("\r");
    s.then([&] {
        FILE *f = fopen("short.moa", "wb");
        fputs("short", f);
        fclose(f);
        s.os.file = "short.moa";
    });
    s.click(BUTTON_LOAD);
    s.type("y");
    s.check([&] { CHECK(s.shown("\"short.moa\" is not a character file (too short).")); });
    s.type("\r");
    s.then([&] { s.os.file = "no/such/folder.moa"; });
    s.click(BUTTON_SAVE);
    s.check([&] { CHECK(s.shown("Could not open file \"no/such/folder.moa\".")); });
    s.type("\r");
    s.run();
    CHECK(s.okey.usnr == 5);
}

TEST_CASE("setup screen: a file with only the key, or a longer one, starts with fresh character settings")
{
    for (long size : {(long)sizeof(struct key), (long)(sizeof(struct key) + sizeof(struct pdata) + 10)}) {
        SetupScene s;

        s.okey.usnr = 9;
        client().settings.pdata.show_names = 0;
        client().settings.pdata.xbutton[5].skill_nr = 4;
        strcpy(client().settings.pdata.xbutton[5].name, "Curse");
        REQUIRE(client().settings.save_account("a.moa") == Settings::Moa::ok);
        fs::resize_file("a.moa", (uintmax_t)size);
        strcpy(client().settings.pdata.cname, "Old");
        CHECK(client().settings.load_account("a.moa") == Settings::Moa::ok);
        const int names = client().settings.pdata.show_names, skill = client().settings.pdata.xbutton[5].skill_nr;
        CHECK(s.okey.usnr == 9);
        CHECK(client().settings.pdata.cname[0] == 0);
        CHECK(names == 1);
        CHECK(skill == -1);
        CHECK(std::string(client().settings.pdata.xbutton[5].name) == "-");
    }
}

TEST_CASE("setup screen: a message while the screen is not shown is the system's box")
{
    SetupScene s;

    s.screen.message("Error", "Something.", true);
    CHECK(s.os.boxes == std::vector<std::string>{"Error: Something."});
    CHECK(!s.screen.confirm("Sure?", "Really?"));
}

/* ---- the races ---- */

TEST_CASE("races: race and gender to the template a new character asks for")
{
    CHECK(race_template(1, 1) == 3);  /* Templar M */
    CHECK(race_template(2, 1) == 2);  /* Mercenary M */
    CHECK(race_template(3, 1) == 4);  /* Harakim M */
    CHECK(race_template(4, 1) == 13); /* Seyan'Du M (the server refuses it) */
    CHECK(race_template(1, 2) == 77);
    CHECK(race_template(2, 2) == 76);
    CHECK(race_template(3, 2) == 78);
    CHECK(race_template(7, 1) == 13); /* earned races: as the old dialog did */
}

TEST_CASE("races: the race and gender shown for each server template")
{
    struct {
        int temp, race, sex;
    } cases[] = {
            {2, 2, 1},   {3, 1, 1},   {4, 3, 1},   {13, 4, 1},  {76, 2, 2},  {77, 1, 2},
            {78, 3, 2},  {79, 4, 2},                            /* females used to show Mercenary */
            {544, 5, 1}, {545, 6, 1}, {546, 8, 1}, {547, 7, 1}, /* 546 Sorcerer, 547 Warrior */
            {549, 5, 2}, {550, 6, 2}, {551, 8, 2}, {552, 7, 2}, {543, 0, 1}, {548, 0, 2}, /* God */
            {0, 0, 1},   {999, 0, 1},                                                     /* new account, unknown */
    };

    for (const auto &c : cases) {
        int r = -1, s = -1;

        INFO("template ", c.temp);
        race_of_template(c.temp, &r, &s);
        CHECK(r == c.race);
        CHECK(s == c.sex);
    }
}

TEST_CASE("races: the character sprite next to the race")
{
    CHECK(race_sprite(1, 1) == 0); /* no picture of him */
    KnownSprites sprites;

    sprites.own().read();
    const auto facing_us = [](Picture who) {
        return picture(who) + 48;
    };

    CHECK(picture(Picture::templar_m) > 0);
    CHECK(race_sprite(1, 1) == facing_us(Picture::templar_m));
    CHECK(race_sprite(1, 2) == facing_us(Picture::templar_f));
    CHECK(race_sprite(3, 1) == facing_us(Picture::harakim_m));
    CHECK(race_sprite(7, 1) == facing_us(Picture::warrior_m));
    CHECK(race_sprite(8, 2) == facing_us(Picture::sorcerer_f));
    CHECK(race_sprite(2, 0) == facing_us(Picture::mercenary_m)); /* no gender chosen yet: male */
    CHECK(race_sprite(0, 1) == 0);                               /* no race (new account, God): nothing */
    CHECK(race_sprite(9, 1) == 0);
}

TEST_CASE("races: which races can be chosen")
{
    CHECK(race_choosable(1, true)); /* new character: Templar, Mercenary, Harakim */
    CHECK(race_choosable(2, true));
    CHECK(race_choosable(3, true));
    CHECK_FALSE(race_choosable(4, true)); /* Seyan'Du and the others are earned */
    CHECK_FALSE(race_choosable(8, true));
    CHECK_FALSE(race_choosable(0, true));
    CHECK_FALSE(race_choosable(3, false)); /* existing character: none */
}
