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
 * Client unit tests (make test): packet field helpers (packet.h), the
 * Borland-style borland_random() (compat.h), merc.dat and .moa files (options.cpp), and
 * the setup screen's Name rule. options.cpp is linked as it is; the few
 * globals and functions it uses from the rest of the client are stubbed
 * here.
 */
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

#include "core/compat.h"
#include "platform/platform.h"
#include "null_platform.h"
#include "null_renderer.h"
#include "Common/packet.h"
#include "core/client.h"
#include "app/setup_screen.h"
#include "app/screen.h"
#include "app/cmdline.h"
#include "app/app.h"
#include "core/common.h"
#include "app/client_root.h"

/* the client's globals options.cpp reads and writes */
void load_char(char *name);
void save_char(char *name);

/* the platform calls it makes: record them */
static int confirm_answer = 1, messages = 0;
static char last_message[256];
int setup_confirm(const char *, const char *)
{
    return confirm_answer;
}
void setup_message(const char *, const char *text, int)
{
    messages++;
    snprintf(last_message, sizeof(last_message), "%s", text);
}
void setup_screen_run(void)
{}

/* the screens' events: nothing runs them in the unit tests */
void SetupScreen::key_down(int)
{}
void SetupScreen::character(int)
{}
void SetupScreen::mouse(int, int, int)
{}
void SetupScreen::close_request(void)
{}
void GameScreen::key_down(int)
{}
void GameScreen::character(int)
{}
void GameScreen::mouse(int, int, int)
{}
void GameScreen::wheel(int)
{}
void GameScreen::close_request(void)
{}

/* so_connect is protocol.cpp's (test_protocol.cpp links it); NullPlatform's thread never runs it */

namespace fs = std::filesystem;

/* pdata is packed (Borland layout): CHECK can't bind its fields, so copy */
template <typename T> static T v(T x)
{
    return x;
}

/* chdir into a fresh directory for one test */
struct InTempDir {
    fs::path old, dir;

    InTempDir()
    {
        char tmpl[] = "/tmp/merc-client-test-XXXXXX";

        REQUIRE(mkdtemp(tmpl));
        dir = tmpl;
        old = fs::current_path();
        fs::current_path(dir);
    }
    ~InTempDir()
    {
        std::error_code ec;

        fs::current_path(old, ec);
        fs::remove_all(dir, ec);
    }
};

static std::string slurp(const char *file)
{
    std::ifstream f(file, std::ios::binary);
    std::stringstream ss;

    ss << f.rdbuf();
    return ss.str();
}

TEST_CASE("proto: little-endian fields at any alignment")
{
    unsigned char buf[16] = {};

    put_u16(buf + 1, 0x1234);
    CHECK(buf[1] == 0x34);
    CHECK(buf[2] == 0x12);
    CHECK(get_u16(buf + 1) == 0x1234);

    put_u32(buf + 3, 0xdeadbeef); /* unaligned */
    CHECK(buf[3] == 0xef);
    CHECK(buf[6] == 0xde);
    CHECK(get_u32(buf + 3) == 0xdeadbeefu);
    CHECK(get_s32(buf + 3) == (int)0xdeadbeef);

    put_u16(buf, 0xfffe);
    CHECK(get_u16(buf) == 0xfffe); /* unsigned read: no sign */
    CHECK(get_s16(buf) == -2);     /* signed read: sign-extended */
    int wide = 0x12345;
    put_u16(buf, wide); /* only the low 16 bits */
    CHECK(get_u16(buf) == 0x2345);
}

TEST_CASE("compat: borland_random(n) scales rand() like Borland's (0..n-1)")
{
    srand(12345);
    for (int i = 0; i < 10000; i++) {
        int r = borland_random(37);

        CHECK(r >= 0);
        CHECK(r < 37);
    }
    srand(99);
    int expect = (int)(((long long)rand() * 1000) / ((long long)RAND_MAX + 1));
    srand(99);
    CHECK(borland_random(1000) == expect);
    CHECK(borland_random(1) == 0);
}

TEST_CASE("merc.toml: defaults when there is none")
{
    InTempDir t;

    memset(&client().settings.okey, 0x55, sizeof(client().settings.okey));
    client().settings.do_alpha = 9;
    client().settings.load();
    CHECK(std::string(client().settings.okey.name) == "New Account");
    CHECK(client().settings.okey.usnr == 0);
    CHECK(v(client().settings.pdata.show_names) == 1);
    CHECK(v(client().settings.pdata.xbutton[0].skill_nr) == -1);
    CHECK(std::string(client().settings.pdata.xbutton[11].name) == "-");
    CHECK(client().settings.do_alpha == 2);
    CHECK(client().settings.do_shadow == 1);
    CHECK(client().settings.dosound == 1);
}

TEST_CASE("merc.toml: a save/load round trip")
{
    InTempDir t;

    client().settings.load();
    strcpy(client().settings.okey.name, "Jokester");
    client().settings.okey.usnr = 2515;
    client().settings.okey.pass1 = 0xf1223344;
    client().settings.okey.pass2 = 0x55667788;
    client().settings.okey.race = 3;
    strcpy(client().settings.pdata.cname, "Jokester");
    strcpy(client().settings.pdata.desc, "quote \" and \xe4 byte");
    client().settings.pdata.show_proz = 1;
    strcpy(client().settings.pdata.xbutton[2].name, "Fire");
    client().settings.pdata.xbutton[2].skill_nr = 17;
    strcpy(client().settings.history[3], "/who");
    client().settings.hist_len[3] = 4;
    strcpy(client().settings.words[0], "hello");
    strcpy(client().settings.words[1], "world");
    client().settings.domusic = 1;
    client().settings.do_shadow = 0;
    client().settings.save();

    std::string f = slurp("merc.toml");
    CHECK(f.find("key_usnr = 2515\n") != std::string::npos);
    CHECK(f.find("key_pass1 = " + std::to_string(0xf1223344u) + "\n") != std::string::npos);
    CHECK(f.find("key_name = \"Jokester\"\n") != std::string::npos);
    CHECK(!fs::exists("merc.toml.new"));

    memset(&client().settings.okey, 0, sizeof(client().settings.okey));
    memset(&client().settings.pdata, 0, sizeof(client().settings.pdata));
    memset(client().settings.history, 0, sizeof(client().settings.history));
    memset(client().settings.words, 0, sizeof(client().settings.words));
    client().settings.domusic = 0;
    client().settings.do_shadow = 1;
    client().settings.load();
    CHECK(client().settings.okey.usnr == 2515);
    CHECK(client().settings.okey.pass1 == 0xf1223344u);
    CHECK(client().settings.okey.pass2 == 0x55667788u);
    CHECK(client().settings.okey.race == 3);
    CHECK(std::string(client().settings.pdata.cname) == "Jokester");
    CHECK(std::string(client().settings.pdata.desc) == "quote \" and \xe4 byte");
    CHECK(std::string(client().settings.pdata.xbutton[2].name) == "Fire");
    CHECK(v(client().settings.pdata.xbutton[2].skill_nr) == 17);
    CHECK(std::string(client().settings.history[3]) == "/who");
    CHECK(std::string(client().settings.words[1]) == "world");
    CHECK(client().settings.domusic == 1);
    CHECK(client().settings.do_shadow == 0);
}

TEST_CASE("merc.toml: a key the file lacks keeps its default, a damaged file gives the defaults")
{
    InTempDir t;

    FILE *f = fopen("merc.toml", "wb");
    fputs("key_usnr = 77\nshadow = 0\n", f);
    fclose(f);
    client().settings.load();
    CHECK(client().settings.okey.usnr == 77);
    CHECK(client().settings.do_shadow == 0);
    CHECK(client().settings.do_alpha == 2);
    CHECK(v(client().settings.pdata.show_names) == 1);
    CHECK(std::string(client().settings.okey.name) == "New Account");

    f = fopen("merc.toml", "wb");
    fputs("key_usnr = = nonsense\n", f);
    fclose(f);
    client().settings.load();
    CHECK(client().settings.okey.usnr == 0);
    CHECK(client().settings.do_shadow == 1);
}

TEST_CASE("merc.toml: the old Borland merc.dat is read once and written as merc.toml")
{
    InTempDir t;
    std::string dat(85109, '\0');

    memcpy(dat.data() + 84568, "Jokester", 8);          /* pdata.cname */
    memcpy(dat.data() + 85045, "\xd3\x09\x00\x00", 4);  /* okey.usnr 2515 */
    memcpy(dat.data() + 85057, "Jokester", 8);          /* okey.name */
    memcpy(dat.data(), "/who", 4);                      /* history[0] */
    memcpy(dat.data() + 20 * 128 + 20 * 4, "hello", 5); /* words[0] */
    FILE *f = fopen("merc.dat", "wb");
    fwrite(dat.data(), 1, dat.size(), f);
    fclose(f);

    client().settings.load();
    CHECK(client().settings.okey.usnr == 2515);
    CHECK(std::string(client().settings.okey.name) == "Jokester");
    CHECK(std::string(client().settings.pdata.cname) == "Jokester");
    CHECK(std::string(client().settings.history[0]) == "/who");
    CHECK(std::string(client().settings.words[0]) == "hello");
    CHECK(fs::exists("merc.toml"));
    CHECK(fs::exists("merc.dat")); /* left where it was */

    client().settings.okey.usnr = 0;
    client().settings.load(); /* now from merc.toml */
    CHECK(client().settings.okey.usnr == 2515);
}

TEST_CASE(".moa: save and load an account")
{
    InTempDir t;
    char name[] = "acct.moa";

    client().settings.load();
    client().settings.okey.usnr = 42;
    strcpy(client().settings.okey.name, "Saved");
    strcpy(client().settings.pdata.desc, "a description");
    messages = 0;
    save_char(name);
    CHECK(messages == 1);
    CHECK(fs::file_size(name) == sizeof(struct key) + sizeof(struct pdata));

    memset(&client().settings.okey, 0, sizeof(client().settings.okey));
    memset(&client().settings.pdata, 0, sizeof(client().settings.pdata));
    confirm_answer = 1;
    load_char(name);
    CHECK(client().settings.okey.usnr == 42);
    CHECK(std::string(client().settings.okey.name) == "Saved");
    CHECK(std::string(client().settings.pdata.desc) == "a description");
    CHECK(client().settings.pdata.changed == 1);

    confirm_answer = 0; /* "Are you sure?" -> no */
    client().settings.okey.usnr = 1;
    load_char(name);
    CHECK(client().settings.okey.usnr == 1);
    confirm_answer = 1;

    char missing[] = "nosuch.moa";
    messages = 0;
    load_char(missing);
    CHECK(messages == 1);
    CHECK(std::string(last_message).find("Could not open") != std::string::npos);
}

TEST_CASE(".moa: a key-only or oversized file resets the character settings")
{
    InTempDir t;
    char name[] = "odd.moa";

    client().settings.load();
    client().settings.okey.usnr = 9;
    save_char(name);
    fs::resize_file(name, sizeof(struct key) + sizeof(struct pdata) + 10);
    strcpy(client().settings.pdata.cname, "Old");
    load_char(name);
    CHECK(client().settings.okey.usnr == 9);
    CHECK(client().settings.pdata.cname[0] == 0);
    CHECK(v(client().settings.pdata.show_names) == 1);
    CHECK(v(client().settings.pdata.xbutton[5].skill_nr) == -1);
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

TEST_CASE("setup screen: race and gender to the template a new character asks for")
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

TEST_CASE("setup screen: Start leaves the race shown on the screen alone")
{
    InTempDir t; /* setup_start saves merc.dat */

    client().login.race = 3; /* Harakim, male */
    client().login.sex = 1;
    setup_start();
    CHECK(client().login.race_template == 4);
    CHECK(client().login.race == 3);          /* was overwritten with 4 = "Seyan'Du" */
    setup_start();                            /* Start again after a failed connection */
    CHECK(client().login.race_template == 4); /* was 13, which the server turns into a Mercenary */
}

TEST_CASE("setup screen: the race and gender shown for each server template")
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
        client().settings.okey.race = c.temp;
        translate_okey2race(&r, &s);
        CHECK(r == c.race);
        CHECK(s == c.sex);
    }
    client().settings.okey.race = 0;
}

TEST_CASE("setup screen: the character sprite next to the race")
{
    CHECK(race_sprite(1, 1) == 2048); /* male Templar, facing the viewer */
    CHECK(race_sprite(1, 2) == 8192);
    CHECK(race_sprite(3, 1) == 4096);  /* Harakim */
    CHECK(race_sprite(7, 1) == 25600); /* Warrior */
    CHECK(race_sprite(8, 2) == 27648); /* Sorcerer F */
    CHECK(race_sprite(2, 0) == 5120);  /* no gender chosen yet: male */
    CHECK(race_sprite(0, 1) == 0);     /* no race (new account, God): nothing */
    CHECK(race_sprite(9, 1) == 0);
}

TEST_CASE("setup screen: which races can be chosen")
{
    CHECK(race_choosable(1, 0)); /* new character: Templar, Mercenary, Harakim */
    CHECK(race_choosable(2, 0));
    CHECK(race_choosable(3, 0));
    CHECK_FALSE(race_choosable(4, 0)); /* Seyan'Du and the others are earned */
    CHECK_FALSE(race_choosable(8, 0));
    CHECK_FALSE(race_choosable(0, 0));
    CHECK_FALSE(race_choosable(3, 2515)); /* existing character: none */
}

TEST_CASE("command line: the built-in server and -h/-p/-d/-t")
{
    /* the built-in server (make SERVER=..., default 127.0.0.1:5555) */
    CHECK(std::string(app().server.host) == MHOST);
    CHECK(app().server.port == MPORT);

    CHECK(parse_cmd("") == 1);
    CHECK(parse_cmd("   ") == 1);

    CHECK(parse_cmd("-h play.example.org -p 5556") == 1);
    CHECK(std::string(app().server.host) == "play.example.org");
    CHECK(app().server.port == 5556);
    CHECK(parse_cmd("-h10.0.0.2 -p5555") == 1); /* the value may follow directly */
    CHECK(std::string(app().server.host) == "10.0.0.2");
    CHECK(app().server.port == 5555);

    /* a too long host is cut to what fits */
    CHECK(parse_cmd(("-h " + std::string(200, 'a')).c_str()) == 1);
    CHECK(strlen(app().server.host) == sizeof(app().server.host) - 1);

    CHECK(parse_cmd("-d gfx") == 1);
    CHECK(std::string(app().data_dir) == "gfx/");
    CHECK(parse_cmd("-d gfx/") == 1); /* no second '/' */
    CHECK(std::string(app().data_dir) == "gfx/");

    app().tricky = 0;
    CHECK(parse_cmd("-t") == 1);
    CHECK(app().tricky == 1);

    app().gpu = 0;
    CHECK(parse_cmd("-g") == 1);
    CHECK(app().gpu == 1);
    CHECK(parse_cmd("-s") == 1);
    CHECK(app().gpu == 0);

    CHECK(parse_cmd("-x") == -1);   /* unknown option */
    CHECK(parse_cmd("-h") == -1);   /* missing value */
    CHECK(parse_cmd("-p 0") == -1); /* not a port */
    CHECK(parse_cmd("-p 70000") == -1);
    CHECK(parse_cmd("server") == -2); /* not an option */
}

/* every case runs on a NullPlatform and a NullRenderer (null_platform.h,
   null_renderer.h) */
int main(int argc, char **argv)
{
    NullPlatform platform;
    NullRenderer renderer;
    doctest::Context context(argc, argv);

    app().platform = &platform;
    app().renderer = &renderer;
    return context.run();
}
