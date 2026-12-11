/*
 * Client unit tests (make test): packet field helpers (packet.h), the
 * Borland random() (compat.h), merc.dat and .moa files (options.cpp), and
 * the setup screen's Name rule. options.cpp is linked as it is; the few
 * globals and functions it uses from the rest of the client are stubbed
 * here.
 */
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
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
#include "Common/packet.h"
#include "core/client.h"
#include "app/setup_screen.h"
#include "app/cmdline.h"
#include "app/app.h"
#include "core/common.h"

/* the client's globals options.cpp reads and writes */
char history[20][128];
int hist_len[20];
char words[2048][40];
int domusic, dosound;
int do_alpha = 2, do_shadow = 1;
int ui_classic; /* game/layout.cpp */
extern struct key okey;
extern int race, sex, login_race;
extern struct pdata pdata;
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
int plat_thread_start(void (*)(void *), void *, int)
{
    return 0;
}
void setup_screen_run(void)
{}

/* what the command line sets elsewhere (sprite_files.cpp, render.cpp) */
char path[256];
int tricky_flag;
/* so_connect is protocol.cpp's (test_protocol.cpp links it); the thread stub never runs it */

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

TEST_CASE("compat: random(n) scales rand() like Borland's (0..n-1)")
{
    srand(12345);
    for (int i = 0; i < 10000; i++) {
        int r = random(37);

        CHECK(r >= 0);
        CHECK(r < 37);
    }
    srand(99);
    int expect = (int)(((long long)rand() * 1000) / ((long long)RAND_MAX + 1));
    srand(99);
    CHECK(random(1000) == expect);
    CHECK(random(1) == 0);
}

TEST_CASE("merc.dat: defaults when there is none")
{
    InTempDir t;

    memset(&okey, 0x55, sizeof(okey));
    do_alpha = 9;
    load_options();
    CHECK(std::string(okey.name) == "New Account");
    CHECK(okey.usnr == 0);
    CHECK(v(pdata.show_names) == 1);
    CHECK(v(pdata.xbutton[0].skill_nr) == -1);
    CHECK(std::string(pdata.xbutton[11].name) == "-");
    CHECK(do_alpha == 2);
    CHECK(do_shadow == 1);
    CHECK(dosound == 1);
    CHECK(ui_classic == 0);
}

TEST_CASE("merc.dat: the Borland layout, and a save/load round trip")
{
    InTempDir t;

    load_options();
    strcpy(okey.name, "Jokester");
    okey.usnr = 2515;
    okey.pass1 = 0x11223344;
    okey.pass2 = 0x55667788;
    okey.race = 3;
    strcpy(pdata.cname, "Jokester");
    pdata.show_proz = 1;
    strcpy(history[3], "/who");
    hist_len[3] = 4;
    domusic = 1;
    do_shadow = 0;
    ui_classic = 1;
    save_options();

    std::string f = slurp("merc.dat");
    REQUIRE(f.size() == 85113);
    CHECK(get_u32(f.data() + 85109) == 1);               /* ui_classic, added at the end */
    CHECK(memcmp(f.data() + 84568, "Jokester", 8) == 0); /* pdata.cname */
    CHECK(get_u32(f.data() + 85045) == 2515);            /* okey.usnr */
    CHECK(get_u32(f.data() + 85049) == 0x11223344);      /* okey.pass1 */
    CHECK(memcmp(f.data() + 85057, "Jokester", 8) == 0); /* okey.name */

    memset(&okey, 0, sizeof(okey));
    memset(&pdata, 0, sizeof(pdata));
    memset(history, 0, sizeof(history));
    domusic = 0;
    do_shadow = 1;
    ui_classic = 0;
    load_options();
    CHECK(okey.usnr == 2515);
    CHECK(okey.pass2 == 0x55667788u);
    CHECK(okey.race == 3);
    CHECK(std::string(pdata.cname) == "Jokester");
    CHECK(std::string(history[3]) == "/who");
    CHECK(domusic == 1);
    CHECK(do_shadow == 0);
    CHECK(ui_classic == 1);
}

TEST_CASE("merc.dat: a file from before the layout choice gets the modern layout")
{
    InTempDir t;

    load_options();
    okey.usnr = 78;
    do_shadow = 0;
    ui_classic = 1;
    save_options();
    fs::resize_file("merc.dat", 85109); /* before ui_classic */
    okey.usnr = 0;
    do_shadow = 1;
    load_options();
    CHECK(okey.usnr == 78);
    CHECK(do_shadow == 0);
    CHECK(ui_classic == 0);
}

TEST_CASE("merc.dat: an older file without the last two options keeps the rest")
{
    InTempDir t;

    load_options();
    okey.usnr = 77;
    save_options();
    fs::resize_file("merc.dat", 85101); /* before do_alpha / do_shadow */
    okey.usnr = 0;
    do_alpha = 0;
    load_options();
    CHECK(okey.usnr == 77);
    CHECK(do_alpha == 2); /* default for the missing part */
}

TEST_CASE(".moa: save and load an account")
{
    InTempDir t;
    char name[] = "acct.moa";

    load_options();
    okey.usnr = 42;
    strcpy(okey.name, "Saved");
    strcpy(pdata.desc, "a description");
    messages = 0;
    save_char(name);
    CHECK(messages == 1);
    CHECK(fs::file_size(name) == sizeof(struct key) + sizeof(struct pdata));

    memset(&okey, 0, sizeof(okey));
    memset(&pdata, 0, sizeof(pdata));
    confirm_answer = 1;
    load_char(name);
    CHECK(okey.usnr == 42);
    CHECK(std::string(okey.name) == "Saved");
    CHECK(std::string(pdata.desc) == "a description");
    CHECK(pdata.changed == 1);

    confirm_answer = 0; /* "Are you sure?" -> no */
    okey.usnr = 1;
    load_char(name);
    CHECK(okey.usnr == 1);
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

    load_options();
    okey.usnr = 9;
    save_char(name);
    fs::resize_file(name, sizeof(struct key) + sizeof(struct pdata) + 10);
    strcpy(pdata.cname, "Old");
    load_char(name);
    CHECK(okey.usnr == 9);
    CHECK(pdata.cname[0] == 0);
    CHECK(v(pdata.show_names) == 1);
    CHECK(v(pdata.xbutton[5].skill_nr) == -1);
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

    race = 3; /* Harakim, male */
    sex = 1;
    setup_start();
    CHECK(login_race == 4);
    CHECK(race == 3);       /* was overwritten with 4 = "Seyan'Du" */
    setup_start();          /* Start again after a failed connection */
    CHECK(login_race == 4); /* was 13, which the server turns into a Mercenary */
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
        okey.race = c.temp;
        translate_okey2race(&r, &s);
        CHECK(r == c.race);
        CHECK(s == c.sex);
    }
    okey.race = 0;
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
    CHECK(std::string(path) == "gfx/");
    CHECK(parse_cmd("-d gfx/") == 1); /* no second '/' */
    CHECK(std::string(path) == "gfx/");

    tricky_flag = 0;
    CHECK(parse_cmd("-t") == 1);
    CHECK(tricky_flag == 1);

    CHECK(parse_cmd("-x") == -1);   /* unknown option */
    CHECK(parse_cmd("-h") == -1);   /* missing value */
    CHECK(parse_cmd("-p 0") == -1); /* not a port */
    CHECK(parse_cmd("-p 70000") == -1);
    CHECK(parse_cmd("server") == -2); /* not an option */
}
