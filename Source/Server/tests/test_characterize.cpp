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
 * Characterisation tests: today's results of game rules that the
 * scripts reach rarely or not at all (tests/coverage.sh), pinned before the
 * code moves into classes. Each test folds the results over many inputs
 * into one number; a changed number means changed behaviour (to find out
 * which input, print the individual results). They pin what the code does,
 * right or wrong: a deliberate change re-records the number.
 */
#include "testutil.h"

#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "core/raise_cost.h"
#include "game/characters/depot.h"
#include "game/items/items.h"
#include "game/npc/brains/npc_brain.h"
#include "game/npc/brains/stunrun_brain.h"
#include "game/npc/brains/generic_brain.h"
#include "game/npc/brains/city_attack_brain.h"
#include "game/npc/brains/malte_brain.h"
#include "game/npc/sights/npc_sight.h"
#include "game/npc/sights/city_guard_sight.h"
#include "app/game.h"
#include "app/console.h"
#include "app/app.h"

#include "characterize.h"
#include "core/helper.h"
#include "game/characters/do.h"
#include "game/god/god.h"
#include "game/skills/skill_driver.h"
#include "game/skills/spell_steps.h"
#include "Common/legacy_codes.h"

TEST_CASE("rules: ranks and the experience needed for them")
{
    Digest d;

    for (int v = 0; v < 20000000; v += 997) {
        d.add(Ranks::rank_of(v));
    }
    for (int v = 0; v < 2000000; v += 31) {
        d.add(Ranks::to_next(v));
    }
    CHECK(d.h == 0xec5fed41c408f9c3ULL);
}

TEST_CASE("rules: the cost of raising attributes, hitpoints, endurance, mana and skills")
{
    Digest d;

    for (int v = 0; v < 130; v++) {
        for (int diff = 1; diff <= 4; diff++) {
            d.add(RaiseCost::attrib(v, diff));
            d.add(RaiseCost::hp(v, diff));
            d.add(RaiseCost::end(v, diff));
            d.add(RaiseCost::mana(v, diff));
            d.add(RaiseCost::skill(v, diff));
        }
    }
    CHECK(d.h == 0xd11850d38de6f914ULL);
}

TEST_CASE("rules: spell immunity")
{
    Digest d;

    for (int power = 0; power < 300; power += 3) {
        for (int immun = 0; immun < 300; immun += 7) {
            d.add(spell_immunity(power, immun));
        }
    }
    CHECK(d.h == 0x8eaa48d0cf6fa3b0ULL);
}

TEST_CASE("rules: raising and lowering a player's values")
{
    OpenWorld w;
    int cn = 1; /* Dorun, a player in the test world */
    Digest d;

    ensure_see_map();
    bool is_player = (world.chars[cn].flags & CF_PLAYER) != 0;
    REQUIRE(is_player);
    world.chars[cn].points = 5000000;
    capture_stderr([&] {
        for (int round = 0; round < 3; round++) {
            for (int n = 0; n < 5; n++) {
                d.add(Character(cn).as_played().raise_attrib(n));
            }
            d.add(Character(cn).as_played().raise_hp());
            d.add(Character(cn).as_played().raise_end());
            d.add(Character(cn).as_played().raise_mana());
            for (int n = 0; n < 50; n++) {
                d.add(Character(cn).as_played().raise_skill(n));
            }
        }
        d.add(Character(cn).as_player().lower_hp());
        d.add(Character(cn).as_player().lower_mana());
        Character(cn).update();
    });
    d.add(world.chars[cn].points);
    d.add(world.chars[cn].hp[0]);
    d.add(world.chars[cn].hp[ST_TOTAL]);
    d.add(world.chars[cn].mana[0]);
    d.add(world.chars[cn].mana[ST_TOTAL]);
    for (int n = 0; n < 5; n++) {
        d.add(world.chars[cn].attrib[n][0]);
        d.add(world.chars[cn].attrib[n][ST_TOTAL]);
    }
    for (int n = 0; n < 50; n++) {
        d.add(world.chars[cn].skill[n][0]);
        d.add(world.chars[cn].skill[n][ST_TOTAL]);
    }
    CHECK(d.h == 0x9229f06e4ddb5826ULL);
}

TEST_CASE("pathfinder: a target no path was found to stays bad until the next tick")
{
    OpenWorld w;
    Pathfinder &pf = game().pathfinder;
    int cn = first_npc();

    pf.init();
    world.globals->ticker = 1000;
    CHECK_FALSE(pf.is_bad_target(10, 10));
    pf.add_bad_target(10, 10);
    CHECK(pf.is_bad_target(10, 10));
    CHECK(pf.find(Character(cn), 10, 10, 0, 0, 0) == -1); /* refused at once */
    world.globals->ticker++;
    CHECK_FALSE(pf.is_bad_target(10, 10));
    CHECK(pf.find(Character(cn), 0, 10, 0, 0, 0) == -1); /* off the map: not remembered */
    CHECK_FALSE(pf.is_bad_target(0, 10));
}

TEST_CASE("rules: the ban list, from god commands and the console, and who it keeps out")
{
    OpenWorld w;
    Digest d;
    int god = 1, co = first_npc();
    std::string msg;

    game().bans.clear();
    auto fold = [&]() {
        std::vector<unsigned char> bytes = game().bans.bytes();
        for (size_t i = sizeof(int); i < bytes.size(); i++) { /* the array (the size is added below) */
            d.add(bytes[i]);
        }
        for (const std::string &line : ban_list()) {
            for (char c : line) {
                d.add(c);
            }
        }
        for (unsigned int a = 0; a < 40; a++) {
            d.add(game().bans.is_banned((int)(a * 0x01010101u + 0x0a000000u)));
        }
        d.add(game().bans.size());
    };

    for (int round = 0; round < 60; round++) {
        unsigned int addr = 0x0100000au + (unsigned)(round % 23) * 0x00010000u + (unsigned)round * 0x01000000u;

        for (int n = 80; n < 90; n++) {
            {
                const int value = (n - 80 < round % 4) ? (int)(addr + (unsigned)n * 0x0101u) : 0;
                set_old_slot(world.chars[co], 'a', n, value);
            }
        }
        switch (round % 5) {
        case 0:
            god_add_ban(Character(god), Character(co));
            break;
        case 1:
            d.add(ban_address("Console", addr, msg));
            break;
        case 2:
            d.add(ban_character("Console", co, msg));
            break;
        case 3:
            god_del_ban(Character(god), (round * 7) % (game().bans.size() + 1));
            break;
        case 4:
            d.add(ban_remove((round * 3) % (game().bans.size() + 2)));
            break;
        }
        fold();
    }
    /* full: the god command and the console stop at their limits */
    for (int round = 0; round < 260; round++) {
        {
            const int value = (int)(0x0b000000u + (unsigned)round * 0x00000100u + 7u);
            set_old_slot(world.chars[co], 'a', 80, value);
        }
        if (round % 2) {
            god_add_ban(Character(god), Character(co));
        } else {
            d.add(ban_address("Console", 0x0c000000u + (unsigned)round * 0x0100u + 9u, msg));
        }
    }
    fold();
    CHECK(game().bans.size() == 249);
    CHECK(d.h == 0x87278183c0feb5cbULL);
    game().bans.clear();
}

namespace {

/* the name and word lists from data/, plus a reload of each: with changed
   files, then with the files gone */
const char *filter_inputs[] = {"ass",      "Ass",   "bass",       "classic",         "Hello there",
                               "FUCK you", "fu ck", "pussycat",   "abcdefghijklmno", "abcdefghijklmnop",
                               "",         "ab",    "Ashole!",    "you asshole",     "nice weather today",
                               "zzzqq",    "qqzzz", "x\tzzz\tqq", "mixed CaSe Shit", "cunt"};

void fold_filter(Digest &d)
{
    char buf[300];

    for (const char *s : filter_inputs) {
        strcpy(buf, s);
        d.add(game().names.is_bad_name(buf));
        strcpy(buf, s);
        d.add(game().names.is_bad_word(buf));
        d.add(strcmp(buf, s)); /* the sentence is not changed */
    }
    std::string long_one(251, 'a');
    strcpy(buf, (long_one + "ass").c_str());
    d.add(game().names.is_bad_word(buf));
    std::string at_limit(247, 'b');
    strcpy(buf, (at_limit + "ass").c_str());
    d.add(game().names.is_bad_word(buf));
}

} // namespace

TEST_CASE("rules: the bad name and bad word lists, as loaded and reloaded")
{
    TempDir dir;
    Cwd cwd(dir.path);
    Digest d;

    fs::copy_file(source_dir() / "data/badnames.txt", "badnames.txt");
    fs::copy_file(source_dir() / "data/badwords.txt", "badwords.txt");
    game().names.load_names();
    game().names.load_words();
    fold_filter(d);

    /* inner spaces go, short entries are skipped, the list is replaced */
    write_file("badnames.txt", "zz z\nab\n  qq q  \r\n");
    write_file("badwords.txt", "zz zqq\nq\r\nweath er\n");
    game().names.load_names();
    game().names.load_words();
    fold_filter(d);

    /* files gone: the names stay, the words are cleared */
    fs::remove("badnames.txt");
    fs::remove("badwords.txt");
    game().names.load_names();
    game().names.load_words();
    fold_filter(d);
    CHECK(d.h == 0xf07f4eb3d1dbc0e5ULL);

    fs::copy_file(source_dir() / "data/badnames.txt", "badnames.txt");
    fs::copy_file(source_dir() / "data/badwords.txt", "badwords.txt");
    game().names.load_names();
    game().names.load_words();
}

TEST_CASE("rules: muting a player who swears")
{
    OpenWorld w;
    Digest d;
    int cn = 1352; /* Tomtane, a player in the test world: only players' lines are checked */
    char good[] = "nice weather today", bad[] = "you asshole";

    game().names.load_words();
    world.chars[cn].flags &= ~CF_SHUTUP;
    world.chars[cn].player.bad_words = 0;
    for (int n = 0; n < 12; n++) {
        Character(cn).as_player().player_analyser((n % 3) ? bad : good);
        d.add(world.chars[cn].player.bad_words);
        d.add(!!(world.chars[cn].flags & CF_SHUTUP));
    }
    CHECK(d.h == 13612959262270137200ULL);
}

namespace {

/* lab 9's switch banks: first switch (x, y; the others below it), door */
const struct {
    int x, y, doorx, doory;
} lab9_banks[5] = {{23, 707, 23, 720}, {23, 727, 23, 741}, {23, 747, 23, 761}, {23, 767, 31, 781}, {23, 787, 19, 803}};

void fold_text(Digest &d, const char *s)
{
    for (; *s; s++) {
        d.add(*s);
    }
}

void fold_lab9_bank(Digest &d, int b)
{
    for (int n = 0; n < 6; n++) {
        int in = world.map[lab9_banks[b].x + (lab9_banks[b].y + n) * MAPX].it;
        d.add(in);
        d.add(world.items[in].data[IDD_LAB9SWITCH_STATE]);
        d.add(world.items[in].active);
        fold_text(d, world.items[in].description);
    }
    int door = world.map[lab9_banks[b].doorx + lab9_banks[b].doory * MAPX].it;
    d.add(door);
    d.add(world.items[door].data[IDD_LAB9DOOR_CLOSED]);
    d.add(world.items[door].active);
    d.add((long long)world.items[door].flags);
}

} // namespace

TEST_CASE("rules: lab 9's switch banks: the questions, every setting, the doors")
{
    OpenWorld w;
    Digest d;
    int pl = 1;

    ensure_see_map();
    bool is_player = v(world.chars[pl].flags) & CF_PLAYER;
    REQUIRE(is_player);
    srandom(9);
    game().riddles.init();
    for (int b = 0; b < 5; b++) {
        fold_lab9_bank(d, b);
    }
    /* every setting of each bank, one switch at a time (Gray code): the
       right one opens the door, the next closes it again */
    int opened = 0;
    for (int b = 0; b < 5; b++) {
        for (int k = 1; k < 64; k++) {
            int n = __builtin_ctz(k);
            int in = world.map[lab9_banks[b].x + (lab9_banks[b].y + n) * MAPX].it;
            d.add(item_kind(IDR_LAB9SWITCH).use(Character(pl), Item(in)));
            int door = world.map[lab9_banks[b].doorx + lab9_banks[b].doory * MAPX].it;
            opened += world.items[door].active != 0;
            fold_lab9_bank(d, b);
        }
    }
    CHECK(opened > 0);
    /* the doors from each side, and closed by the game (cn 0): closing
       draws new questions */
    int ox = world.chars[pl].x, oy = world.chars[pl].y;
    for (int b = 0; b < 5; b++) {
        int door = world.map[lab9_banks[b].doorx + lab9_banks[b].doory * MAPX].it;
        const int dx[] = {1, -1, 0, 0}, dy[] = {0, 0, -1, 1};
        for (int s = 0; s < 4; s++) {
            world.chars[pl].x = (short)(lab9_banks[b].doorx + dx[s]);
            world.chars[pl].y = (short)(lab9_banks[b].doory + dy[s]);
            d.add(item_kind(IDR_LAB9DOOR).use(Character(pl), Item(door)));
            fold_lab9_bank(d, b);
        }
        world.chars[pl].x = (short)ox;
        world.chars[pl].y = (short)oy;
        d.add(item_kind(IDR_LAB9DOOR).use(Character(0), Item(door)));
        fold_lab9_bank(d, b);
    }
    CHECK(d.h == 0x6148493d643cffd8ULL);
}

TEST_CASE("rules: lab 9's riddlers: riddles, answers, attempts and the time limit")
{
    OpenWorld w;
    Digest d;
    int pl = 1, other = 1352;
    std::vector<int> riddlers;

    ensure_see_map();
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & CF_PLAYER) &&
            world.chars[cn].npc.know_area >= RIDDLE_MIN_AREA && world.chars[cn].npc.know_area <= RIDDLE_MAX_AREA) {
            riddlers.push_back(cn);
        }
    }
    REQUIRE(riddlers.size() == 5);
    bool other_player = v(world.chars[other].flags) & CF_PLAYER;
    REQUIRE(other_player);
    int solved = 0, timed_out = 0;

    char wrong[] = "is it a teapot?", nothing[] = "";
    char every[] = "ALPHABET BARK BROOM DARKNESS DARK ECHO ICE PROMISE SHADOW SNOWFLAKE SNOW FUTURE TOMORROW DEW "
                   "ANCHOR BUBBLE COFFIN GRAVE TOMB HOLE MATCH MOON FROST MEMORY MEMORIES SHOES SHOE WRONG PIPE "
                   "ASHES CANDLE EYES EYE FOOTSTEPS STEPS STEP ICICLE ICICLES NAME NAMES LEAVES LEAF ONION ONIONS "
                   "TOWEL THORN PRICK SLIVER PLOW COALS COAL GLOVE GLOVES MIRROR OCEAN SEA RING RIVER RUST SILENCE "
                   "SQUARE WATER SPONGE SPONGES FIRE KEYHOLE KNOWLEDGE WISDOM NOTHING SECRET STAIR STEPS TEMPER "
                   "THIMBLE TIME ETERNITY WATERFALL FALLS WIND STORM";
    auto fold_player = [&](int cn) {
        d.add(world.chars[cn].player.riddler);
        d.add(world.chars[cn].x);
        d.add(world.chars[cn].y);
    };

    for (size_t r = 0; r < riddlers.size(); r++) {
        int riddler = riddlers[r];

        for (int round = 0; round < 4; round++) {
            srandom((unsigned)(r * 10 + round));
            Character(pl).transfer_to(world.chars[riddler].x, world.chars[riddler].y);
            game().riddles.pose(Character(riddler), Character(pl));
            fold_player(pl);
            /* someone the riddler isn't asking */
            world.chars[other].player.riddler = riddler;
            d.add(game().riddles.hear(Character(other), every));
            fold_player(other);
            switch (round) {
            case 0: /* three wrong answers: start over */
                for (int a = 0; a < 4; a++) {
                    d.add(game().riddles.hear(Character(pl), a % 2 ? nothing : wrong));
                    fold_player(pl);
                }
                break;
            case 1: /* one wrong, then right: off to the next room */
            case 3:
                d.add(game().riddles.hear(Character(pl), wrong));
                REQUIRE(v(world.chars[pl].player.riddler) == riddler);
                d.add(game().riddles.hear(Character(pl), every));
                solved += world.chars[pl].player.riddler == 0;
                fold_player(pl);
                d.add(game().riddles.hear(Character(pl), every));
                fold_player(pl);
                break;
            case 2: /* too slow */
                for (int t = 0; t < RIDDLE_TIMEOUT + 2; t++) {
                    npc_brain(Character(riddler)).high(Character(riddler).as_npc());
                    if (t > RIDDLE_TIMEOUT - 3) {
                        fold_player(pl);
                    }
                }
                timed_out += world.chars[pl].player.riddler == 0;
                d.add(game().riddles.hear(Character(pl), every));
                fold_player(pl);
                break;
            }
        }
    }
    CHECK(solved == 10);
    CHECK(timed_out == 5);
    CHECK(d.h == 12226611754169537695ULL);
}

/* the log lines f() wrote, wherever an earlier test left the log */
std::string logged(const std::function<void()> &f)
{
    static std::string lines;

    lines.clear();
    app().log.set_listener([](const char *line, bool, LogEcho) { lines += std::string(line) + "\n"; });
    std::string err = capture_stderr(f);
    app().log.set_listener(nullptr);
    return lines + err;
}

TEST_CASE("rules: the count of client commands, and the god command that lists them")
{
    /* command bytes no client sends (CL_* are 0..33 and 255), so what other
       tests counted can't reach these lines: counts far above theirs, and
       the list shows a type only above a sixteenth of the top count */
    const struct {
        int cmd, count;
    } feed[] = {{200, 160000}, {201, 10001}, {202, 10000}, {203, 5000}, {204, 20000}};
    Connection &c = game().net.connection(MAXPLAYER - 1);
    Digest d;

    (void)c;
    for (auto &f : feed) {
        for (int n = 0; n < f.count; n++) {
            game().command_stats.count(f.cmd);
        }
    }
    std::string out = logged([] { game().command_stats.log(); });
    /* the lines for our types, without the share of the total (which
       counts what other tests sent) */
    for (auto &f : feed) {
        char head[32];
        snprintf(head, sizeof(head), "cl type %d: ", f.cmd);
        size_t at = out.find(head);
        d.add(f.cmd);
        d.add(at != std::string::npos);
        if (at != std::string::npos) {
            d.add(atoi(out.c_str() + at + strlen(head)));
        }
    }
    CHECK(d.h == 0xda107bd5eedb7063ULL);
}

TEST_CASE("rules: build mode: the level new pentagrams get, as set by #diffi")
{
    OpenWorld w;
    Digest d;
    int god = first_npc(), plain = 0;
    unsigned long long flags = world.chars[god].flags;
    std::vector<int> free_tiles;

    for (int cn = god + 1; cn < MAXCHARS && !plain; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && is_npc(cn) && !(world.chars[cn].flags & CF_GOD)) {
            plain = cn;
        }
    }
    REQUIRE(plain);
    for (int m = MAPX * 10; m < MAPX * MAPY && free_tiles.size() < 12; m++) {
        if (!world.map[m].it && !world.map[m].fsprite && m % MAPX > 0) {
            free_tiles.push_back(m);
        }
    }
    REQUIRE(free_tiles.size() == 12);

    world.chars[god].flags |= CF_GOD;
    const struct {
        int who; /* 0 = no command, 1 = the god, 2 = a character who isn't one */
        const char *say;
        int tmpl;
    } steps[] = {{0, nullptr, 508},     {1, "#diffi 5", 509},  {1, "#diffi 0", 803},   {2, "#diffi 9", 508},
                 {1, "#diffi -3", 508}, {1, "#diffi 120", 2},  {1, "#diffi 120", 509}, {1, "#diffi", 803},
                 {1, "#diffi 77", 1},   {1, "#diffi 21", 508}, {0, nullptr, 509},      {1, "#diffi 7x", 803}};
    size_t i = 0;
    for (auto &s : steps) {
        if (s.who) {
            char text[32];
            snprintf(text, sizeof(text), "%s", s.say);
            Character(s.who == 1 ? god : plain).say(text);
        }
        int m = free_tiles[i++];
        game().builder.drop(m % MAPX, m / MAPX, s.tmpl);
        int in = world.map[m].it;
        d.add(in != 0);
        d.add(world.map[m].fsprite);
        if (in) {
            d.add(world.items[in].driver);
            d.add(world.items[in].data[IDD_PENTA_NUMBER]);
            d.add(world.items[in].data[IDD_PENTA_LEVEL]);
            d.add(world.items[in].temp);
        }
    }
    world.chars[god].flags = flags;
    CHECK(d.h == 7011282655845902817ULL);
}

TEST_CASE("rules: the bytes sent per packet type, and the god command that lists them")
{
    /* message types the server never sends (the tags are 1..38), with counts far above
       what other tests sent */
    const struct {
        int type, bytes;
    } feed[] = {{120, 1600000}, {121, 100016}, {122, 100000}, {123, 50000}, {124, 200000}};
    OpenWorld w;
    Connection &c = game().net.connection(MAXPLAYER - 1);
    Digest d;
    unsigned char buf[16] = {};
    bool own_buffers = !c.tbuf;

    if (own_buffers) {
        c.allocate();
    }
    for (auto &f : feed) {
        buf[0] = (unsigned char)f.type;
        for (int n = 0; n < f.bytes / 16; n++) {
            c.tptr = 0;
            c.queue(buf, 16);
        }
    }
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    std::string out = logged([] {
        int god = first_npc();
        unsigned long long flags = world.chars[god].flags;
        char text[] = "#pktcnt";
        world.chars[god].flags |= CF_GOD;
        Character(god).say(text);
        world.chars[god].flags = flags;
    });
    /* the lines for our types, without the share of the total (which
       counts what other tests sent) */
    for (auto &f : feed) {
        char head[32];
        snprintf(head, sizeof(head), "pkt type %2d: ", f.type);
        size_t at = out.find(head);
        d.add(f.type);
        d.add(at != std::string::npos);
        if (at != std::string::npos) {
            d.add(atoi(out.c_str() + at + strlen(head)));
        }
    }
    CHECK(d.h == 891758960222486533ULL);
}

TEST_CASE("rules: the profiler: the ten busiest tasks every two seconds, to the characters who asked")
{
    OpenWorld w;
    Digest d;
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    int cn = first_npc();
    bool own_buffers = !c.tbuf;

    if (own_buffers) {
        c.allocate();
    }
    world.chars[cn].connection = nr;
    world.chars[cn].flags |= CF_PROF;
    c.usnr = cn;
    c.sock = 1000000; /* "connected": nothing here reads or writes it */

    /* far more than anything the rest of the tests ran up */
    auto busy = [](int task, unsigned long long amount) {
        game().profiler.stop(task, game().profiler.start() - amount);
    };
    /* what cn was told when the next report came, as "font:text" lines */
    auto report = [&]() {
        std::string out;
        for (int n = 0; n < 2 * TICKS * 2 && out.empty(); n++) {
            c.tptr = 0;
            game().profiler.tick();
            std::string line, told = legacy_bytes(c);
            for (size_t i = 0; i + 16 <= told.size(); i += 16) {
                int font = (unsigned char)told[i] - SV_LOG;
                for (size_t j = 1; j < 16 && told[i + j]; j++) {
                    line += told[i + j];
                }
                if (!line.empty() && line.back() == '\n') {
                    out += std::to_string(font) + ":" + line;
                    line.clear();
                }
            }
        }
        return out;
    };
    auto fold = [&](const std::string &out) {
        /* the names and fonts; the shares depend on the speed test */
        size_t at = 0;
        while (at < out.size()) {
            size_t end = out.find('\n', at);
            std::string line = out.substr(at, end - at);
            size_t pct = line.find_last_of(' ');
            for (char ch : line.substr(0, pct == std::string::npos ? line.size() : pct)) {
                d.add(ch);
            }
            at = end + 1;
        }
    };

    const int first[] = {3, 43, 12, 0, 25, 45, 1, 44, 7, 16, 30, 8};
    for (int i = 0; i < 12; i++) {
        busy(first[i], (unsigned long long)(40 - i) * 100000000000000ULL);
    }
    busy(100, 50 * 100000000000000ULL); /* out of range: not counted */
    busy(-1, 50 * 100000000000000ULL);
    std::string out = report();
    fold(out);
    /* the table starts again after each report */
    busy(13, 3 * 100000000000000ULL);
    busy(42, 2 * 100000000000000ULL);
    busy(13, 2 * 100000000000000ULL);
    out = report();
    size_t lines = 0;
    for (char ch : out) {
        lines += ch == '\n';
    }
    d.add(lines >= 3);
    fold(out.substr(0, out.find("\n", out.find("\n") + 1) + 1)); /* the first two */

    world.chars[cn].flags &= ~CF_PROF;
    world.chars[cn].connection = 0;
    c.usnr = 0;
    c.sock = 0;
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    CHECK(d.h == 12248984457649450393ULL);
}

TEST_CASE("rules: the message of the day: read from mod.txt, the first 120 bytes go with the challenge")
{
    TempDir dir;
    Cwd cwd(dir.path);
    Digest d;
    auto sent = [&]() {
        for (int i = 0; i < 120; i++) { /* the text as the challenge carries it, up to 120 bytes */
            d.add((unsigned char)game().motd.get()[i]);
        }
    };
    auto write_mod = [](const std::string &text) {
        FILE *f = fopen("mod.txt", "wb");
        REQUIRE(f);
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
    };

    game().motd.load(); /* no mod.txt */
    sent();
    write_mod("Welcome to the test server.\n");
    game().motd.load();
    sent();
    std::string longer;
    for (int i = 0; i < 200; i++) {
        longer += (char)('A' + i % 26);
    }
    write_mod(longer); /* only 130 bytes are read, 120 sent */
    game().motd.load();
    sent();
    write_mod("short");
    game().motd.load();
    sent();
    write_mod("");
    game().motd.load();
    sent();
    remove("mod.txt");
    game().motd.load();
    sent();

    CHECK(d.h == 12015640005181739449ULL);
}

TEST_CASE("rules: finding a character by name: prefixes, exact names, players before NPCs, \"self\"")
{
    OpenWorld w;
    Digest d;

    /* names of several kinds: players logged in and out, NPCs, bodies */
    std::vector<int> some;
    for (int cn = 1; cn < MAXCHARS && some.size() < 400; cn += 3) {
        if (world.chars[cn].used != USE_EMPTY) {
            some.push_back(cn);
        }
    }
    REQUIRE(some.size() == 400);
    /* make three players share a prefix with an NPC, one of them "online" */
    std::vector<int> pl; /* the two players: out, online; then a usurped NPC after them, out */
    for (int cn = 1; cn < MAXCHARS && pl.size() < 2; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            pl.push_back(cn);
        }
    }
    REQUIRE(pl.size() == 2);
    int pa = pl[0], pb = pl[1], pc = 0;
    for (int cn = pb + 1; cn < MAXCHARS && !pc; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && is_npc(cn) && cn != first_npc()) {
            pc = cn;
        }
    }
    REQUIRE(pc);
    world.chars[pc].flags |= CF_USURP;
    int npc = first_npc();
    strcpy(world.chars[npc].name, "Qwertzfoo");
    strcpy(world.chars[pa].name, "Qwertzbar");
    strcpy(world.chars[pb].name, "Qwertzbaz");
    strcpy(world.chars[pc].name, "Qwertzbay");
    world.chars[pa].x = 0;
    world.chars[pc].x = 0;
    world.chars[pb].x = world.chars[pb].x ? world.chars[pb].x : 10;
    some.push_back(npc);
    some.push_back(pa);
    some.push_back(pb);
    some.push_back(pc);

    std::vector<std::string> names = {"",          "q",         "qw",         "Qwertz", "QWERTZB", "qwertzbar",
                                      "qwertzbaz", "qwertzfoo", "qwertzbarx", "self",   "SELF",    "Se"};
    for (int cn : some) {
        std::string n = world.chars[cn].name;
        for (size_t len = 1; len <= n.size() + 1; len++) {
            names.push_back(n.substr(0, len));
        }
        std::string up = n;
        for (char &ch : up) {
            ch = (char)toupper((unsigned char)ch);
        }
        names.push_back(up);
    }
    for (const std::string &n : names) {
        d.add(Character::find(n.c_str()).nr());
        d.add(Character(npc).find_named(n.c_str()).nr());
    }
    /* a body by its name is not found; a used-up slot neither */
    world.chars[pb].flags |= CF_BODY;
    d.add(Character::find("Qwertzbaz").nr());
    d.add(Character::find("Qwertzba").nr());
    world.chars[pa].used = USE_EMPTY;
    d.add(Character::find("Qwertzba").nr());
    d.add(Character::find("Qwertz").nr());
    MESSAGE("names ", names.size(), ", digest ", d.h);
    CHECK(d.h == 11521531756062820988ULL);
}

/* raising and lowering at their edges: a value of 0, just under, at and
   over its maximum, points just short of, at and over the cost; lowering
   at a bare value of 10-12, with its experience taken back */
TEST_CASE("rules: raising and lowering at the edges")
{
    OpenWorld w;
    const int cn = 1;
    struct character &ch = world.chars[cn];
    struct character saved = ch;
    Digest d;

    enum {
        ATTRIB,
        HP,
        END,
        MANA,
        SKILL
    };

    for (int kind = ATTRIB; kind <= SKILL; kind++) {
        for (int n : {0, 2, 4}) { /* which attribute or skill */
            for (int start : {0, 1, 5}) {
                for (int below_max : {-1, 0, 1, 2}) { /* bare = max - below_max */
                    for (int short_by : {-1, 0, 1}) { /* points = cost - short_by */
                        ch = saved;
                        int mx = 40 + start * 7, v = start ? mx - below_max : 0, diff = 2 + n;
                        int cost = 0;
                        bool ok = false;
                        switch (kind) {
                        case ATTRIB:
                            ch.attrib[n][ST_MAX] = (unsigned char)mx;
                            ch.attrib[n][ST_BARE] = (unsigned char)v;
                            ch.attrib[n][ST_DIFFICULTY] = (unsigned char)diff;
                            cost = RaiseCost::attrib(v, diff);
                            ch.points = cost - short_by;
                            ok = Character(cn).as_played().raise_attrib(n);
                            d.add(ch.attrib[n][ST_BARE]);
                            break;
                        case HP:
                            ch.hp[ST_MAX] = (unsigned short)mx;
                            ch.hp[ST_BARE] = (unsigned short)v;
                            ch.hp[ST_DIFFICULTY] = (unsigned short)diff;
                            cost = RaiseCost::hp(v, diff);
                            ch.points = cost - short_by;
                            ok = Character(cn).as_played().raise_hp();
                            d.add(ch.hp[ST_BARE]);
                            break;
                        case END:
                            ch.end[ST_MAX] = (unsigned short)mx;
                            ch.end[ST_BARE] = (unsigned short)v;
                            ch.end[ST_DIFFICULTY] = (unsigned short)diff;
                            cost = RaiseCost::end(v, diff);
                            ch.points = cost - short_by;
                            ok = Character(cn).as_played().raise_end();
                            d.add(ch.end[ST_BARE]);
                            break;
                        case MANA:
                            ch.mana[ST_MAX] = (unsigned short)mx;
                            ch.mana[ST_BARE] = (unsigned short)v;
                            ch.mana[ST_DIFFICULTY] = (unsigned short)diff;
                            cost = RaiseCost::mana(v, diff);
                            ch.points = cost - short_by;
                            ok = Character(cn).as_played().raise_mana();
                            d.add(ch.mana[ST_BARE]);
                            break;
                        default:
                            ch.skill[n][ST_MAX] = (unsigned char)mx;
                            ch.skill[n][ST_BARE] = (unsigned char)v;
                            ch.skill[n][ST_DIFFICULTY] = (unsigned char)diff;
                            cost = RaiseCost::skill(v, diff);
                            ch.points = cost - short_by;
                            ok = Character(cn).as_played().raise_skill(n);
                            d.add(ch.skill[n][ST_BARE]);
                            break;
                        }
                        d.add(ok);
                        d.add(ch.points);
                        d.add(ch.points_tot);
                        d.add((int)(ch.flags & CF_UPDATE));
                    }
                }
            }
        }
    }
    for (int v : {0, 9, 10, 11, 12, 13, 100}) { /* lowering hp and mana */
        for (int diff : {1, 3}) {
            ch = saved;
            ch.hp[ST_BARE] = (unsigned short)v;
            ch.hp[ST_DIFFICULTY] = (unsigned short)diff;
            ch.points_tot = 1000000;
            d.add(Character(cn).as_player().lower_hp());
            d.add(ch.hp[ST_BARE]);
            d.add(ch.points_tot);
            ch = saved;
            ch.mana[ST_BARE] = (unsigned short)v;
            ch.mana[ST_DIFFICULTY] = (unsigned short)diff;
            ch.points_tot = 1000000;
            d.add(Character(cn).as_player().lower_mana());
            d.add(ch.mana[ST_BARE]);
            d.add(ch.points_tot);
        }
    }
    ch = saved;

    MESSAGE("raise edges digest ", d.h);
    CHECK(d.h == 13459190151505455570ULL);
}
