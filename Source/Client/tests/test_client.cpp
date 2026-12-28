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
 * Borland-style borland_random() (compat.h), merc.toml and merc.dat
 * (settings.cpp) and the command line.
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
#include "temp_folder.h"
#include "Common/packet.h"
#include "core/client.h"
#include "app/screen.h"
#include "app/text_file.h"
#include "app/cmdline.h"
#include "app/app.h"
#include "core/common.h"
#include "app/client_root.h"

namespace fs = std::filesystem;

/* pdata is packed (Borland layout): CHECK can't bind its fields, so copy */
template <typename T> static T v(T x)
{
    return x;
}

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
    const TempFolder folder;

    memset(&client().settings.okey, 0x55, sizeof(client().settings.okey));
    client().settings.load();
    CHECK(std::string(client().settings.okey.name) == "New Account");
    CHECK(client().settings.okey.usnr == 0);
    CHECK(v(client().settings.pdata.show_names) == 1);
    CHECK(v(client().settings.pdata.xbutton[0].skill_nr) == -1);
    CHECK(std::string(client().settings.pdata.xbutton[11].name) == "-");
    CHECK(client().settings.dosound == 1);
}

TEST_CASE("merc.toml: a save/load round trip")
{
    const TempFolder folder;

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
}

TEST_CASE("merc.toml: walls and trees are hidden each by itself; a file that knows one switch means both")
{
    const TempFolder folder;
    Settings &set = client().settings;

    for (const auto &[walls, trees] : {std::pair{0, 1}, std::pair{1, 0}, std::pair{1, 1}, std::pair{0, 0}}) {
        set.load();
        set.pdata.hide = walls;
        set.hide_trees = trees;
        set.save();
        set.pdata.hide = set.hide_trees = 7;
        set.load();
        CHECK(v(set.pdata.hide) == walls);
        CHECK(set.hide_trees == trees);
    }
    for (int hide : {1, 0}) {
        std::ofstream("merc.toml") << "hide = " << hide << "\n";
        set.load();
        CHECK(v(set.pdata.hide) == hide);
        CHECK(set.hide_trees == hide);
    }
}

TEST_CASE("merc.toml: a key the file lacks keeps its default, a damaged file gives the defaults")
{
    const TempFolder folder;

    FILE *f = fopen("merc.toml", "wb");
    fputs("key_usnr = 77\nshadow = 0\n", f); /* (a setting there is no more) */
    fclose(f);
    client().settings.load();
    CHECK(client().settings.okey.usnr == 77);
    CHECK(v(client().settings.pdata.show_names) == 1);
    CHECK(std::string(client().settings.okey.name) == "New Account");

    f = fopen("merc.toml", "wb");
    fputs("key_usnr = = nonsense\n", f);
    fclose(f);
    client().settings.load();
    CHECK(client().settings.okey.usnr == 0);
}

TEST_CASE("merc.toml: more hotkeys than there are buttons are left out, and nothing behind them is touched")
{
    const TempFolder folder;
    std::ofstream f("merc.toml");

    f << "buttons = [\n";
    for (int n = 0; n < 20; n++) {
        f << "  [\"K" << n << "\", " << 30 + n << "],\n";
    }
    f << "]\n";
    f.close();
    client().settings = Settings{};
    client().settings.okey.usnr = 0;
    client().settings.load();
    CHECK(v(client().settings.pdata.xbutton[11].skill_nr) == 41);
    CHECK(client().settings.okey.usnr == 0); /* (the key lies right behind the buttons) */
    CHECK(client().settings.domusic == 0);
}

TEST_CASE("merc.toml: the old Borland merc.dat is read once and written as merc.toml")
{
    const TempFolder folder;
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

TEST_CASE("command line: the built-in server and -h/-p/-d")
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

    CHECK(parse_cmd("-x") == -1); /* unknown option */
    CHECK(parse_cmd("-h") == -1); /* missing value */
    CHECK(parse_cmd("-d") == -1);
    CHECK(parse_cmd("-p 0") == -1); /* not a port */
    CHECK(parse_cmd("-p 70000") == -1);
    CHECK(parse_cmd("server") == -2); /* not an option */
}

TEST_CASE("the pictures come from the source tree if there is one, else from the program's own copy")
{
    const TempFolder tree;
    const std::string source = "../../../../Resources/Sprites";

    app().data_dir[0] = 0; /* no -d (another case gives one) */
    fs::create_directories("Source/Client/build/linux/sprites");
    fs::current_path("Source/Client/build/linux");
    CHECK(sprites_folder() == "sprites"); /* downloaded: nothing else is there */

    fs::create_directories(source);
    CHECK(sprites_folder() == "sprites"); /* a folder of that name that holds something else */

    fs::create_directories(fs::path(source) / "ground");
    CHECK(sprites_folder() == source);

    REQUIRE(parse_cmd("-d .") == 1); /* asked for its own */
    CHECK(sprites_folder() == "./sprites");
    app().data_dir[0] = 0;
}

/* every case runs on a NullPlatform and a NullRenderer (null_platform.h,
   null_renderer.h) */
TEST_CASE("text file: it is replaced only when all of it could be written")
{
    const TempFolder folder;
    std::string text = "left over";
    auto write = [](const char *what) {
        return [what](FILE *f) {
            fputs(what, f);
        };
    };

    CHECK(!read_text_file("a.toml", text));
    CHECK(text == "");
    CHECK(replace_text_file("a.toml", write("one\n")));
    CHECK(replace_text_file("a.toml", write("two\n")));
    CHECK(read_text_file("a.toml", text));
    CHECK(text == "two\n");
    CHECK(!fs::exists("a.toml.new"));

    fs::create_symlink("/dev/full", "a.toml.new"); /* the disk is full */
    CHECK(!replace_text_file("a.toml", write("three\n")));
    CHECK(read_text_file("a.toml", text));
    CHECK(text == "two\n");
}

int main(int argc, char **argv)
{
    NullPlatform platform;
    NullRenderer renderer;
    doctest::Context context(argc, argv);

    app().platform = &platform;
    app().renderer = &renderer;
    return context.run();
}
