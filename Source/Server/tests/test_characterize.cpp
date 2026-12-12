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
 * Characterisation tests: today's results of game rules that the golden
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

TEST_CASE("rules: rank differences, ranges and experience scaling between characters")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 60);
    Digest d;

    REQUIRE(npcs.size() == 60);
    for (int cn : npcs) {
        for (int co : npcs) {
            d.add(Character(cn).rank_diff(Character(co)));
            d.add(Character(cn).abs_rank_diff(Character(co)));
            d.add(Character(cn).in_attack_range(Character(co)));
            d.add(Character(cn).in_group_range(Character(co)));
            d.add(Character(cn).scale_exp(Character(co), 1000));
            d.add(Character(cn).has_in_group(Character(co)));
        }
    }
    CHECK(d.h == 0x91d5699126d6b037ULL);
}

TEST_CASE("rules: what characters can see, and where they can go")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 40);
    Digest d;

    ensure_see_map();
    REQUIRE(npcs.size() == 40);
    for (int cn : npcs) {
        for (int co : npcs) {
            d.add(Character(cn).sees(Character(co)));
        }
        int x = world.chars[cn].x, y = world.chars[cn].y;
        for (int dx = -6; dx <= 6; dx += 2) {
            for (int dy = -6; dy <= 6; dy += 2) {
                d.add(game().visibility.can_see(Character(cn), x, y, x + dx, y + dy, 15));
                d.add(game().visibility.can_go(x, y, x + dx, y + dy));
            }
        }
        d.add(Character(cn).fight_skill());
        d.add(Character(cn).score());
    }
    CHECK(d.h == 0x0523c63aeae2199bULL);
}

TEST_CASE("rules: the shared sight and walking map: reused per spot, range edges, no monster rule")
{
    /* can_see_from and can_go share one map and recompute it only when the
       spot changes (whichever of the two made it last: kept); can_see_from
       never takes the monsters' MF_NOMONST rule; can_go reaches 15 tiles */
    OpenWorld w;
    ensure_see_map();
    Digest d;
    Rng r(0x5ee9);

    const int cx = 400, cy = 400;
    for (int y = cy - 25; y <= cy + 25; y++) {
        for (int x = cx - 25; x <= cx + 25; x++) {
            int m = x + y * MAPX;
            world.map[m].flags &= ~(unsigned long long)(MF_SIGHTBLOCK | MF_MOVEBLOCK | MF_NOMONST);
            world.map[m].it = 0;
            int k = r.next(12);
            if (k == 0) {
                world.map[m].flags |= MF_SIGHTBLOCK;
            } else if (k == 1) {
                world.map[m].flags |= MF_MOVEBLOCK;
            } else if (k == 2) {
                world.map[m].flags |= MF_NOMONST;
            }
        }
    }
    int fx = cx, fy = cy;
    for (int round = 0; round < 3000; round++) {
        switch (r.next(5)) {
        case 0:
            fx = cx + r.range(-3, 3);
            break;
        case 1:
            fy = cy + r.range(-3, 3);
            break;
        case 2:
            fx = cx + r.range(-3, 3);
            fy = cy + r.range(-3, 3);
            break;
        default: /* the same spot */
            break;
        }
        int dist = r.next(4) == 0 ? r.range(14, 17) : r.range(0, 17);
        int tx = fx + (r.next(2) ? dist : r.range(-dist, dist));
        int ty = fy + (r.next(2) ? r.range(-dist, dist) : (r.next(2) ? dist : -dist));
        if (r.next(2)) {
            d.add(game().visibility.can_see_from(fx, fy, tx, ty, r.next(3) ? 15 : 16));
        } else {
            d.add(game().visibility.can_go(fx, fy, tx, ty));
        }
    }
    CHECK(d.h == 6564043281596682012ULL);
}

TEST_CASE("rules: item values, depot costs and ageing")
{
    OpenWorld w;
    std::vector<int> items = items_in_world(3000);
    Digest d;

    REQUIRE(items.size() == 3000);
    for (int in : items) {
        d.add(Item(in).value());
        d.add(Depot::cost(Item(in)));
    }
    for (int in : items) {
        d.add(item_age(in));
        d.add(world.items[in].current_age[0]);
        d.add(world.items[in].current_age[1]);
        d.add(world.items[in].damage_state);
    }
    CHECK(d.h == 0x681bba61390a532aULL);
}

TEST_CASE("rules: hurting characters, and the experience for it")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 40);
    Digest d;

    ensure_see_map();
    REQUIRE(npcs.size() == 40);
    srandom(1);
    capture_stderr([&] {
        for (size_t i = 0; i + 1 < npcs.size(); i += 2) {
            int cn = npcs[i], co = npcs[i + 1];

            for (int dam = 1; dam < 400; dam *= 3) {
                d.add(Character(co).hurt(Character(cn), dam, 0));
                d.add(world.chars[co].a_hp);
                d.add(world.chars[co].used);
            }
            d.add(Character(co).hurt(Character(cn), 50, 1)); /* damage of type 1 (magic) */
            d.add(Character(co).hurt(Character(cn), 50, 2));
            d.add(world.chars[co].a_hp);
            Character(cn).give_exp(500, 0, -1);
            d.add(world.chars[cn].points);
            d.add(world.chars[cn].points_tot);
        }
    });
    d.add(random());
    CHECK(d.h == 0x6a4b9efdfbcee22bULL);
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
    d.add(world.chars[cn].hp[5]);
    d.add(world.chars[cn].mana[0]);
    d.add(world.chars[cn].mana[5]);
    for (int n = 0; n < 5; n++) {
        d.add(world.chars[cn].attrib[n][0]);
        d.add(world.chars[cn].attrib[n][5]);
    }
    for (int n = 0; n < 50; n++) {
        d.add(world.chars[cn].skill[n][0]);
        d.add(world.chars[cn].skill[n][5]);
    }
    CHECK(d.h == 0x9229f06e4ddb5826ULL);
}

TEST_CASE("rules: the pathfinder's first steps, one search after another (stale nodes included)")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 120);
    Digest d;

    Pathfinder &pf = game().pathfinder;

    pf.init();
    REQUIRE(npcs.size() == 120);
    for (int round = 0; round < 3; round++) {
        for (size_t i = 0; i < npcs.size(); i++) {
            int cn = npcs[i], co = npcs[(i * 7 + round) % npcs.size()];
            int x = world.chars[cn].x, y = world.chars[cn].y;

            d.add(pf.find(Character(cn), x + 5 - round * 3, y + 4, 0, 0, 0));
            d.add(pf.find(Character(cn), world.chars[co].x, world.chars[co].y, 1, 0, 0));
            d.add(pf.find(Character(cn), x + 2, y - 7, 2, x - 3, y + 1));
            world.globals->ticker++; /* bad targets expire */
        }
    }
    CHECK(d.h == 0x25afd1850f7bf8ffULL);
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

TEST_CASE("rules: which item numbers new items get, as items come and go")
{
    OpenWorld w;
    Digest d;
    int temp = 0;

    for (int n = 1; n < MAXTITEM && !temp; n++) {
        if (world.item_templates[n].used != USE_EMPTY && !(world.item_templates[n].flags & IF_UNIQUE)) {
            temp = n;
        }
    }
    REQUIRE(temp);

    /* free some of the world's items first, so the free list has gaps */
    std::vector<int> some = items_in_world(400);
    REQUIRE(some.size() == 400);
    for (size_t i = 0; i < some.size(); i += 3) {
        world.items[some[i]].used = USE_EMPTY;
    }
    game().item_pool.init();

    std::vector<int> made;
    for (int round = 0; round < 600; round++) {
        int in = Item::create(temp).nr();
        d.add(in);
        if (in) {
            made.push_back(in);
        }
        /* now and then an item goes away again: some just made, some old */
        if (round % 7 == 3 && !made.empty()) {
            world.items[made[(round * 13) % made.size()]].used = USE_EMPTY;
        }
        if (round % 11 == 5) {
            world.items[some[(round * 5) % some.size()]].used = USE_EMPTY;
        }
        if (round == 300) {
            game().item_pool.init();
        }
    }
    CHECK(d.h == 0x95602b11d736c664ULL);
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
            world.chars[co].data[n] = (n - 80 < round % 4) ? (int)(addr + (unsigned)n * 0x0101u) : 0;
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
        world.chars[co].data[80] = (int)(0x0b000000u + (unsigned)round * 0x00000100u + 7u);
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
    int cn = 1344; /* Litan, a player in the test world: only players' lines are checked */
    char good[] = "nice weather today", bad[] = "you asshole";

    game().names.load_words();
    world.chars[cn].flags &= ~CF_SHUTUP;
    world.chars[cn].data[CHD_BADWORDS] = 0;
    for (int n = 0; n < 12; n++) {
        Character(cn).as_player().player_analyser((n % 3) ? bad : good);
        d.add(world.chars[cn].data[CHD_BADWORDS]);
        d.add(!!(world.chars[cn].flags & CF_SHUTUP));
    }
    CHECK(d.h == 0xbceaf2531179a370ULL);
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
    int pl = 1, other = 1344;
    std::vector<int> riddlers;

    ensure_see_map();
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && !(world.chars[cn].flags & CF_PLAYER) &&
            world.chars[cn].data[NPD_KNOWAREA] >= RIDDLE_MIN_AREA &&
            world.chars[cn].data[NPD_KNOWAREA] <= RIDDLE_MAX_AREA) {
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
        d.add(world.chars[cn].data[CHD_RIDDLER]);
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
            world.chars[other].data[CHD_RIDDLER] = riddler;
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
                REQUIRE(v(world.chars[pl].data[CHD_RIDDLER]) == riddler);
                d.add(game().riddles.hear(Character(pl), every));
                solved += world.chars[pl].data[CHD_RIDDLER] == 0;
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
                timed_out += world.chars[pl].data[CHD_RIDDLER] == 0;
                d.add(game().riddles.hear(Character(pl), every));
                fold_player(pl);
                break;
            }
        }
    }
    CHECK(solved == 10);
    CHECK(timed_out == 5);
    CHECK(d.h == 0x39d498353c696e90ULL);
}

TEST_CASE("rules: the sight and movement caches, in mixed sequences")
{
    OpenWorld w;
    std::vector<int> npcs = chars_where(is_npc, 60);
    Digest d;
    unsigned int rnd = 12345;
    auto roll = [&rnd](unsigned int n) {
        rnd = rnd * 1103515245u + 12345u;
        return (rnd >> 16) % n;
    };
    Visibility &vis = game().visibility;

    ensure_see_map();
    REQUIRE(npcs.size() == 60);

    /* the origins: where the NPCs stand, and a few tiles next to that */
    std::vector<std::pair<int, int>> spots;
    for (int cn : npcs) {
        int x = world.chars[cn].x, y = world.chars[cn].y;
        spots.push_back({x, y});
        spots.push_back({x + 1, y - 2});
    }
    /* a tile an NPC may not see across makes the monster flag matter */
    int nomonst = 0;
    for (auto [x, y] : spots) {
        for (int dy = -15; dy <= 15; dy++) {
            for (int dx = -15; dx <= 15; dx++) {
                int m = (x + dx) + (y + dy) * MAPX;
                if (m >= 0 && m < MAPX * MAPY && (world.map[m].flags & MF_NOMONST)) {
                    nomonst++;
                }
            }
        }
    }
    CHECK(nomonst > 0);

    static const int dists[] = {3, 8, 15, 16};
    int hit0 = vis.hits(), miss0 = vis.misses();
    for (int step = 0; step < 6000; step++) {
        int cn = npcs[roll((unsigned)npcs.size())];
        auto [fx, fy] = spots[roll(8) < 5 ? roll(8) : roll((unsigned)spots.size())];
        int tx = fx + (int)roll(31) - 15, ty = fy + (int)roll(31) - 15;
        int maxdist = dists[roll(4)];

        switch (roll(10)) {
        case 0:
        case 1:
        case 2:
        case 3: {
            /* sometimes as a monster, sometimes not, sometimes usurped */
            unsigned int kin = world.chars[cn].kindred;
            unsigned long long flags = world.chars[cn].flags;
            switch (roll(3)) {
            case 0:
                world.chars[cn].kindred = kin | KIN_MONSTER;
                break;
            case 1:
                world.chars[cn].kindred = kin & ~KIN_MONSTER;
                break;
            default:
                world.chars[cn].kindred = kin | KIN_MONSTER;
                world.chars[cn].flags = flags | CF_USURP;
                break;
            }
            d.add(vis.can_see(Character(cn), fx, fy, tx, ty, maxdist));
            world.chars[cn].kindred = kin;
            world.chars[cn].flags = flags;
            const Visibility::View &view = vis.view(Character(cn));
            d.add(view.x);
            d.add(view.y);
            Digest v;
            for (int i = 0; i < 40 * 40; i++) {
                v.add(view.vis[i]);
            }
            d.add((long long)v.h);
            break;
        }
        case 4:
        case 5:
            d.add(vis.can_see(Character(), fx, fy, tx, ty, maxdist));
            break;
        case 6:
        case 7:
        case 8:
            d.add(vis.can_go(fx, fy, tx, ty));
            break;
        default:
            vis.reset_go(fx + (int)roll(9) - 4, fy + (int)roll(9) - 4);
            break;
        }
    }
    d.add(vis.hits() - hit0);
    d.add(vis.misses() - miss0);
    CHECK(d.h == 0xe53c7d28afbcac28ULL);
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

    c.state = LoginState::connect; /* not playing: plr_cmd only counts */
    for (auto &f : feed) {
        c.inbuf[0] = (unsigned char)f.cmd;
        for (int n = 0; n < f.count; n++) {
            game().client_commands.run(game().net.connection(MAXPLAYER - 1));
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

TEST_CASE("rules: the pentagram quest: how many active pentagrams solve it, round after round")
{
    OpenWorld w;
    Digest d;
    int cn = 0;
    std::vector<int> pentas;

    for (int n = 1; n < MAXCHARS && !cn; n++) {
        if (world.chars[n].used != USE_EMPTY && (world.chars[n].flags & CF_PLAYER)) {
            cn = n;
        }
    }
    REQUIRE(cn);
    world.chars[cn].points_tot = 0; /* rank 0: every pentagram may be used */
    world.globals->players_online = 3;
    game().pentagrams = PentagramQuest(); /* 54, as at start-up */
    /* enough pentagrams for any number the quest can ask for */
    for (int m = MAPX * 10; m < MAPX * MAPY; m++) {
        int count = 0;
        for (int in = 1; in < MAXITEM; in++) {
            if (world.items[in].used != USE_EMPTY && world.items[in].driver == IDR_PENTAGRAM) {
                count++;
            }
        }
        if (count >= 80) {
            break;
        }
        if (!world.map[m].it && !world.map[m].fsprite && m % MAPX > 0) {
            game().builder.drop(m % MAPX, m / MAPX, 508);
        }
    }
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used != USE_EMPTY && world.items[in].driver == IDR_PENTAGRAM) {
            pentas.push_back(in);
        }
    }
    REQUIRE(pentas.size() >= 80);

    srandom(7);
    for (int round = 0; round < 4; round++) {
        int solved_at = -1;
        for (size_t k = 0; k + 1 < pentas.size() && solved_at < 0; k++) {
            /* k pentagrams active (activated by someone else), the last one
               used by cn */
            for (size_t i = 0; i < pentas.size(); i++) {
                world.items[pentas[i]].active = i < k ? (unsigned int)-1 : 0;
            }
            int r = item_kind(IDR_PENTAGRAM).use(Character(cn), Item(pentas.back()));
            d.add(r);
            if (r == 0) {
                solved_at = (int)k + 1;
            }
        }
        d.add(solved_at);
    }
    CHECK(d.h == 10091335260451422071ULL);
}

TEST_CASE("rules: the bytes sent per packet type, and the god command that lists them")
{
    /* packet types the server never sends (SV_* are 0..73, 128 and up for
       the short map updates), with counts far above what other tests sent */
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
    /* and the two totals after the types, by their place */
    d.add(out.find("pkt type 256: ") != std::string::npos);
    d.add(out.find("pkt type 257: ") != std::string::npos);
    CHECK(d.h == 17319959887256021797ULL);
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
    world.chars[cn].player = nr;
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
            std::string line;
            for (int i = 0; i + 16 <= c.tptr; i += 16) {
                int font = c.tbuf[i] - SV_LOG;
                for (int j = 1; j < 16 && c.tbuf[i + j]; j++) {
                    line += (char)c.tbuf[i + j];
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
    world.chars[cn].player = 0;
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

TEST_CASE("rules: the message of the day: read from mod.txt, sent at login")
{
    TempDir dir;
    Cwd cwd(dir.path);
    Digest d;
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    bool own_buffers = !c.obuf;

    if (own_buffers) {
        c.allocate();
    }
    c.sock = 1000000; /* "connected": nothing here reads or writes it */
    auto sent = [&]() {
        c.iptr = c.optr = 0;
        game().motd.send(nr);
        d.add(c.iptr);
        for (int i = 0; i < c.iptr; i++) {
            d.add(c.obuf[i]);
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

    c.sock = 0;
    c.iptr = c.optr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    CHECK(d.h == 2535534311650711545ULL);
}

TEST_CASE("rules: doors, keys, lock picks, levers, the Seyan'du door and the Black Stronghold coins")
{
    OpenWorld w;
    Digest d;
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    const int pl = 1;
    bool own_buffers = !c.tbuf;

    ensure_see_map();
    if (own_buffers) {
        c.allocate();
    }
    world.chars[pl].player = nr;
    c.usnr = pl;
    c.sock = 1000000; /* "connected": nothing here reads or writes it */
    c.tptr = 0;

    auto fold_bytes = [&](const void *p, size_t len) {
        for (size_t i = 0; i < len; i++) {
            d.add(((const unsigned char *)p)[i]);
        }
    };
    /* what pl was told since the last call */
    auto fold_told = [&]() {
        for (int i = 0; i + 16 <= c.tptr; i += 16) {
            fold_bytes(c.tbuf + i, 16);
        }
        c.tptr = 0;
    };
    auto fold_item = [&](int in) {
        fold_bytes(&world.items[in], sizeof(struct item));
    };
    auto fold_pl = [&]() {
        /* whether a slot holds something: the numbers depend on the item pool */
        d.add(world.chars[pl].citem != 0);
        for (int n = 0; n < 40; n++) {
            d.add(world.chars[pl].item[n] != 0);
        }
        fold_told();
    };
    auto first_template = [](int driver) {
        for (int t = 1; t < MAXTITEM; t++) {
            if (world.item_templates[t].used && world.item_templates[t].driver == driver) {
                return t;
            }
        }
        return 0;
    };
    auto clear_hands = [&]() {
        world.chars[pl].citem = 0;
        for (int n = 0; n < 40; n++) {
            world.chars[pl].item[n] = 0;
        }
    };

    /* the doors of the world, in item order */
    std::vector<int> doors, levers, seyan, coins, stars;
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used != USE_ACTIVE || world.items[in].carried) {
            continue;
        }
        int drv = world.items[in].driver;
        unsigned key = world.items[in].data[IDD_DOOR_KEY];
        if ((drv == IDR_DOOR || drv == IDR_INVISDOOR) && (key == 65501 || key == 65502)) {
            stars.push_back(in);
        } else if (drv == IDR_DOOR || drv == IDR_INVISDOOR) {
            doors.push_back(in);
        } else if (drv == IDR_LEVER) {
            levers.push_back(in);
        } else if (drv == IDR_SEYANDOOR) {
            seyan.push_back(in);
        }
    }
    REQUIRE(doors.size() > 20);
    REQUIRE(levers.size() > 0);
    REQUIRE(seyan.size() > 0);
    REQUIRE(stars.size() == 2);
    int lockpick_t = first_template(IDR_LOCKPICK);
    REQUIRE(lockpick_t);

    srandom(11);
    int keyed = 0;
    for (size_t i = 0; i < doors.size(); i++) {
        int door = doors[i];
        int key = (int)world.items[door].data[IDD_DOOR_KEY];
        /* closed (active) and open, each with: nothing, the key in hand,
           the key in the backpack, a lock pick at three skills, the game */
        for (int act = 0; act < 2; act++) {
            for (int how = 0; how < 7; how++) {
                clear_hands();
                world.items[door].active = act ? world.items[door].duration : 0;
                if (how == 6 && i % 3 == 0) {
                    world.items[door].data[IDD_DOOR_KEYVANISH] = 1; /* now and then a key that vanishes */
                }
                if ((how == 1 || how == 2) && key > 0 && key < MAXTITEM && world.item_templates[key].used) {
                    int in2 = Item::create(key).nr();
                    REQUIRE(in2);
                    world.items[in2].carried = pl;
                    if (how == 1) {
                        world.chars[pl].citem = in2;
                    } else {
                        world.chars[pl].item[7] = in2;
                    }
                    keyed++;
                }
                if (how >= 3 && how <= 5) {
                    int in2 = Item::create(lockpick_t).nr();
                    REQUIRE(in2);
                    world.items[in2].carried = pl;
                    world.chars[pl].citem = in2;
                    world.chars[pl].skill[SK_LOCK][5] = (unsigned char)(how == 3 ? 0 : how == 4 ? 40 : 120);
                }
                d.add(item_kind(IDR_DOOR).use(Character(how == 6 && i % 2 ? 0 : pl), Item(door)));
                fold_item(door);
                fold_pl();
                if (world.chars[pl].citem && !(world.chars[pl].citem & 0x80000000)) {
                    fold_item(world.chars[pl].citem);
                }
            }
        }
    }
    CHECK(keyed > 5);

    /* someone standing in the doorway */
    {
        int door = doors[0];
        int m = world.items[door].x + world.items[door].y * MAPX;
        unsigned int old = world.map[m].ch;
        world.map[m].ch = pl;
        d.add(item_kind(IDR_DOOR).use(Character(pl), Item(door)));
        world.map[m].ch = old;
        fold_item(door);
    }

    /* the Black Stronghold coins (players bring them; placed here): one star
       or circle part among empty ones, or a tile left empty, every rotation
       of the four, both star doors */
    static const int loctab[4] = {344487, 343463, 344488, 343464};
    int opened = 0;
    for (int n = 0; n < 4; n++) {
        REQUIRE(v(world.map[loctab[n]].it) == 0u);
    }
    for (int layout = 0; layout < 9; layout++) {
        for (int n = 0; n < 4; n++) {
            if (layout == 8 && n == 1) {
                coins.push_back(0); /* no coin there */
                continue;
            }
            int t = n == layout % 4 && layout < 8 ? (layout < 4 ? IT_BSCOIN_STAR : IT_BSCOIN_CIRCLE) : IT_BSCOIN_EMPTY;
            int in2 = Item::create(t).nr();
            REQUIRE(in2);
            world.items[in2].x = (unsigned short)(loctab[n] % MAPX);
            world.items[in2].y = (unsigned short)(loctab[n] / MAPX);
            world.items[in2].carried = 0;
            world.map[loctab[n]].it = in2;
            coins.push_back(in2);
        }
        for (int k = 0; k < 256; k++) {
            for (int n = 0; n < 4; n++) {
                int in2 = world.map[loctab[n]].it;
                if (!in2) {
                    continue;
                }
                int want = (k >> (2 * n)) & 3;
                for (int s = 0; s < 4 && (int)world.items[in2].data[IDD_COIN_ROTATION] != want; s++) {
                    d.add(item_kind(IDR_BSCOIN).use(Character(pl), Item(in2)));
                }
                fold_item(in2);
            }
            for (int st : stars) {
                d.add(sub_door_driver(Item(st)));
                world.items[st].active = world.items[st].duration;
                int r = item_kind(IDR_DOOR).use(Character(pl), Item(st));
                opened += r;
                d.add(r);
                fold_item(st);
                fold_pl();
            }
        }
        d.add(item_kind(IDR_BSCOIN).use(Character(0), Item(coins.back())));
        world.items[coins.back()].data[IDD_COIN_ROTATION] = 7; /* out of range wraps to 0 */
        d.add(item_kind(IDR_BSCOIN).use(Character(pl), Item(coins.back())));
        fold_item(coins.back());
        for (int n = 0; n < 4; n++) {
            if (world.map[loctab[n]].it) {
                world.items[world.map[loctab[n]].it].used = USE_EMPTY;
                world.map[loctab[n]].it = 0;
            }
        }
        coins.clear();
    }
    CHECK(opened > 0);

    /* the Seyan'du door: Seyan'du, others, the game */
    for (int sd : seyan) {
        for (int who = 0; who < 3; who++) {
            unsigned int kin = world.chars[pl].kindred;
            world.chars[pl].kindred = who == 0 ? (kin | KIN_SEYAN_DU) : (kin & ~KIN_SEYAN_DU);
            d.add(item_kind(IDR_SEYANDOOR).use(Character(who == 2 ? 0 : pl), Item(sd)));
            world.chars[pl].kindred = kin;
            fold_item(sd);
            fold_pl();
        }
    }

    /* levers: what they switch, twice (the second time it is active) */
    for (int lv : levers) {
        for (int t = 0; t < 2; t++) {
            d.add(item_kind(IDR_LEVER).use(Character(pl), Item(lv)));
            int in2 = world.map[world.items[lv].data[IDD_LEVER_TARGET]].it;
            d.add(in2);
            if (in2) {
                fold_item(in2);
            }
        }
    }

    /* the lock pick used on its own */
    int pick = Item::create(lockpick_t).nr();
    d.add(item_kind(IDR_LOCKPICK).use(Character(pl), Item(pick)));
    fold_pl();

    clear_hands();
    world.chars[pl].player = 0;
    c.usnr = 0;
    c.sock = 0;
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    CHECK(opened == 8);
    CHECK(d.h == 18175745578396486540ULL);
}

TEST_CASE("rules: the map: lights, daylight, and characters stepping on and off tiles")
{
    OpenWorld w;
    Digest d;
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    const int pl = 1;
    bool own_buffers = !c.tbuf;

    ensure_see_map();
    srandom(5);
    if (own_buffers) {
        c.allocate();
    }
    c.usnr = pl;
    c.sock = 1000000; /* "connected": nothing here reads or writes it */
    c.tptr = 0;

    auto fold_told = [&]() {
        for (int i = 0; i + 16 <= c.tptr; i += 16) {
            for (int k = 0; k < 16; k++) {
                d.add(c.tbuf[i + k]);
            }
        }
        c.tptr = 0;
    };
    /* light and daylight share of the tiles around (x,y) */
    auto fold_area = [&](int x, int y, int r) {
        for (int yy = max(0, y - r); yy <= min(MAPY - 1, y + r); yy++) {
            for (int xx = max(0, x - r); xx <= min(MAPX - 1, x + r); xx++) {
                int m = xx + yy * MAPX;
                d.add(world.map[m].light);
                d.add(world.map[m].dlight);
            }
        }
    };

    /* the spots: tiles with a lit item, characters with a light, indoor tiles */
    std::vector<int> spots;
    for (int in = 1; in < MAXITEM && spots.size() < 30; in++) {
        if (world.items[in].used == USE_ACTIVE && !world.items[in].carried &&
            (world.items[in].light[0] || world.items[in].light[1])) {
            spots.push_back(world.items[in].x + world.items[in].y * MAPX);
        }
    }
    for (int cn = 1; cn < MAXCHARS && spots.size() < 45; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && world.chars[cn].light && world.chars[cn].x) {
            spots.push_back(world.chars[cn].x + world.chars[cn].y * MAPX);
        }
    }
    for (int m = 0, k = 0; m < MAPX * MAPY && k < 15; m += 9973) {
        if (world.map[m].flags & MF_INDOORS) {
            spots.push_back(m);
            k++;
        }
    }
    spots.push_back(0);               /* the corner */
    spots.push_back(MAPX * MAPY - 1); /* the other corner */
    spots.push_back(5 + 3 * MAPX);    /* near the edge */
    REQUIRE(spots.size() > 40);

    unsigned int dl = world.globals->dlight;
    for (int m : spots) {
        int x = m % MAPX, y = m / MAPX;
        game().map.remove_lights(x, y);
        fold_area(x, y, LIGHTDIST + 1);
        game().map.add_lights(x, y);
        fold_area(x, y, LIGHTDIST + 1);
        int s = (int)(random() % 401) - 200;
        game().map.add_light(x, y, s);
        fold_area(x, y, LIGHTDIST + 1);
        game().map.add_light(x, y, -s);
        fold_area(x, y, LIGHTDIST + 1);
        game().map.add_light(x, y, -30000); /* below zero: cut off at 0 */
        fold_area(x, y, 2);
        if (world.map[m].flags & MF_INDOORS) { /* the game only asks for indoor tiles (outdoors divides by 0) */
            game().map.compute_daylight(x, y);
            d.add(world.map[m].dlight);
        }
        for (int g : {0, 100, 256, 1000}) {
            world.globals->dlight = g;
            d.add(Tile::at(x, y).daylight());
            d.add(Tile(m).daylight());
        }
    }
    world.globals->dlight = dl;

    /* stepping: a player and an NPC (with a light) onto every step-action
       tile, a tavern, a no-magic and a death-trap tile and plain ground,
       from a free neighbour; then off again */
    std::vector<int> tiles;
    int tavern = 0, nomagic = 0, deathtrap = 0, plain = 0;
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_ACTIVE && !world.items[in].carried && (world.items[in].flags & IF_STEPACTION)) {
            tiles.push_back(world.items[in].x + world.items[in].y * MAPX);
        }
    }
    size_t steps = tiles.size();
    for (int m = MAPX * 10; m < MAPX * (MAPY - 10); m++) {
        unsigned long long f = world.map[m].flags;
        if (world.map[m].ch || world.map[m].it || (f & MF_MOVEBLOCK)) {
            continue;
        }
        if (!tavern && (f & MF_TAVERN)) {
            tavern = m;
        } else if (!nomagic && (f & MF_NOMAGIC)) {
            nomagic = m;
        } else if (!deathtrap && (f & MF_DEATHTRAP)) {
            deathtrap = m;
        } else if (!plain && !(f & (MF_TAVERN | MF_NOMAGIC | MF_DEATHTRAP)) && m % MAPX > 10) {
            plain = m;
        }
    }
    REQUIRE(steps > 10);
    REQUIRE(tavern);
    REQUIRE(nomagic);
    REQUIRE(plain);
    tiles.push_back(nomagic);
    tiles.push_back(plain);
    if (deathtrap) {
        tiles.push_back(deathtrap);
    }

    int npc = first_npc();
    int moved[3] = {}; /* stayed, sent back, sent on or away */
    static const int dx[8] = {1, -1, 0, 0, 1, -1, 1, -1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    auto step = [&](int cn, int to) {
        int from = 0;
        for (int k = 0; k < 8 && !from; k++) {
            int f = to + dx[k] + dy[k] * MAPX;
            if (!world.map[f].ch && !(world.map[f].flags & MF_MOVEBLOCK) && !world.map[f].it) {
                from = f;
            }
        }
        d.add(from != 0);
        if (!from) {
            return;
        }
        struct character saved = world.chars[cn];
        world.chars[cn].x = world.chars[cn].frx = (unsigned short)(from % MAPX);
        world.chars[cn].y = world.chars[cn].fry = (unsigned short)(from / MAPX);
        world.chars[cn].tox = (unsigned short)(to % MAPX);
        world.chars[cn].toy = (unsigned short)(to / MAPX);
        world.map[from].ch = cn;
        world.map[to].to_ch = cn;
        fold_area(to % MAPX, to / MAPX, 3);

        game().map.remove(Character(cn));
        world.chars[cn].x = world.chars[cn].tox;
        world.chars[cn].y = world.chars[cn].toy;
        game().map.place(Character(cn));

        int at = world.chars[cn].x + world.chars[cn].y * MAPX;
        moved[at == to ? 0 : at == from ? 1 : 2]++;
        d.add(at - to);
        d.add(world.map[at].ch == (unsigned)cn);
        d.add(world.map[to].ch == (unsigned)cn);
        d.add(world.map[to].to_ch);
        d.add(world.map[from].ch);
        d.add((long long)world.chars[cn].flags);
        d.add(world.chars[cn].used);
        d.add(world.chars[cn].a_hp);
        d.add(world.chars[cn].use_nr + world.chars[cn].skill_nr + world.chars[cn].attack_cn + world.chars[cn].goto_x +
              world.chars[cn].goto_y + world.chars[cn].misc_action);
        int spells = 0;
        for (int n = 0; n < 20; n++) {
            spells += world.chars[cn].spell[n] != 0;
        }
        d.add(spells);
        fold_area(to % MAPX, to / MAPX, 3);
        fold_told();

        if (world.chars[cn].used == USE_ACTIVE && world.map[at].ch == (unsigned)cn) {
            game().map.remove(Character(cn));
            spells = 0;
            for (int n = 0; n < 20; n++) {
                spells += world.chars[cn].spell[n] != 0;
            }
            d.add(spells);
            d.add(world.map[at].ch);
            fold_area(to % MAPX, to / MAPX, 3);
        }
        fold_told();
        for (int n = 0; n < 20; n++) {
            if (world.chars[cn].spell[n] && !saved.spell[n]) {
                world.items[world.chars[cn].spell[n]].used = USE_EMPTY;
            }
        }
        for (int mm : {at, from, to}) {
            if (world.map[mm].ch == (unsigned)cn) {
                world.map[mm].ch = 0;
            }
            if (world.map[mm].to_ch == (unsigned)cn) {
                world.map[mm].to_ch = 0;
            }
        }
        world.chars[cn] = saved;
    };

    world.chars[npc].light = 40;
    for (int m : tiles) {
        world.chars[pl].player = nr;
        step(pl, m);
        step(npc, m);
    }
    /* the tavern last: it logs the player out */
    step(npc, tavern);
    world.chars[pl].player = nr;
    step(pl, tavern);

    world.chars[pl].player = 0;
    c.usnr = 0;
    c.sock = 0;
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    CHECK(deathtrap);
    CHECK(moved[1] > 0);
    CHECK(moved[2] > 0);
    CHECK(d.h == 14179145546788392506ULL);
}

TEST_CASE("rules: messages: to one character, around a place, to staff, imps and admins, announcements, notes "
          "to NPCs")
{
    OpenWorld w;
    Digest d;
    const int nconn = 6; /* five listeners and one stale link */
    const int first_nr = MAXPLAYER - nconn;
    bool own_buffers[nconn];

    ensure_see_map();
    srandom(11);

    /* the busiest place: the NPC with the most characters within 12 tiles */
    int centre = 0, most = -1;
    for (int cn = 1; cn < MAXCHARS; cn++) {
        if (world.chars[cn].used != USE_ACTIVE || !is_npc(cn) || !world.chars[cn].x) {
            continue;
        }
        int n = 0;
        for (int co = 1; co < MAXCHARS; co++) {
            if (world.chars[co].used == USE_ACTIVE && world.chars[co].x &&
                abs(world.chars[co].x - world.chars[cn].x) <= 12 && abs(world.chars[co].y - world.chars[cn].y) <= 12) {
                n++;
            }
        }
        if (n > most) {
            most = n;
            centre = cn;
        }
    }
    REQUIRE(most >= 8);
    const int xs = world.chars[centre].x, ys = world.chars[centre].y;

    /* the characters around, nearest first (the map's ch), and a few far away */
    std::vector<int> near;
    for (int r = 0; r <= 12; r++) {
        for (int y = ys - r; y <= ys + r; y++) {
            for (int x = xs - r; x <= xs + r; x++) {
                if (max(abs(x - xs), abs(y - ys)) != r || x < 0 || y < 0 || x >= MAPX || y >= MAPY) {
                    continue;
                }
                int cc = world.map[x + y * MAPX].ch;
                if (cc && world.chars[cc].used == USE_ACTIVE) {
                    near.push_back(cc);
                }
            }
        }
    }
    REQUIRE(near.size() >= 8);
    std::vector<int> far;
    for (int cn = 1; cn < MAXCHARS && far.size() < 2; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && is_npc(cn) && world.chars[cn].x && abs(world.chars[cn].x - xs) > 30) {
            far.push_back(cn);
        }
    }
    REQUIRE(far.size() == 2);

    /* listeners: four near (one of them the speaker), one far; the sixth
       character points at a connection that belongs to someone else */
    const int listener[nconn] = {near[0], near[2], near[4], near[6], far[0], far[1]};
    std::vector<struct character> saved;
    for (int k = 0; k < nconn; k++) {
        saved.push_back(world.chars[listener[k]]);
        Connection &c = game().net.connection(first_nr + k);
        own_buffers[k] = !c.tbuf;
        if (own_buffers[k]) {
            c.allocate();
        }
        c.usnr = k == nconn - 1 ? 0 : listener[k];
        c.sock = 1000000 + k; /* "connected": nothing here reads or writes it */
        c.tptr = 0;
    }
    auto link = [&]() {
        for (int k = 0; k < nconn; k++) {
            world.chars[listener[k]].player = first_nr + k;
        }
    };
    /* what each connection was sent, and whether the stale link was dropped */
    auto fold_told = [&]() {
        for (int k = 0; k < nconn; k++) {
            Connection &c = game().net.connection(first_nr + k);
            d.add(k);
            d.add(c.tptr);
            for (int i = 0; i < c.tptr; i++) {
                d.add(c.tbuf[i]);
            }
            c.tptr = 0;
            d.add(world.chars[listener[k]].player);
        }
    };
    /* what the characters made of a note: every record that changed */
    std::vector<struct character> before(MAXCHARS);
    auto snapshot = [&]() {
        memcpy(before.data(), world.chars.data(), sizeof(struct character) * MAXCHARS);
    };
    auto fold_changed = [&]() {
        for (int cn = 0; cn < MAXCHARS; cn++) {
            if (memcmp(&before[cn], &world.chars[cn], sizeof(struct character))) {
                const unsigned char *p = (const unsigned char *)&world.chars[cn];
                d.add(cn);
                for (size_t i = 0; i < sizeof(struct character); i++) {
                    d.add(p[i]);
                }
            }
        }
    };

    const unsigned long long kinds[] = {0,
                                        CF_STAFF,
                                        CF_IMP,
                                        CF_USURP,
                                        CF_STAFF | CF_NOSTAFF,
                                        CF_GOD,
                                        CF_INVISIBLE,
                                        CF_NOWHO | CF_STAFF,
                                        CF_INVISIBLE | CF_IMP,
                                        CF_GREATERINV | CF_INVISIBLE,
                                        CF_PLAYER,
                                        CF_PLAYER | CF_STAFF | CF_NOWHO};
    const unsigned long long mask =
            CF_STAFF | CF_IMP | CF_USURP | CF_NOSTAFF | CF_GOD | CF_INVISIBLE | CF_NOWHO | CF_GREATERINV | CF_PLAYER;
    const char *const texts[] = {"",
                                 "short",
                                 "exactly fifteen",
                                 "a line of thirty characters...",
                                 "a much longer line of text that takes several packets to send, with a newline\n",
                                 "hello",
                                 "Hi there!",
                                 "what is your name?",
                                 "where can I buy armor?",
                                 "help"};

    for (int round = 0; round < 40; round++) {
        link();
        for (int k = 0; k < nconn; k++) {
            world.chars[listener[k]].flags &= ~mask;
            world.chars[listener[k]].flags |= kinds[random() % ARRAYSIZE(kinds)];
            world.chars[listener[k]].temp = (random() % 4 == 0) ? CT_LGUARD : saved[k].temp;
        }
        const int speaker = listener[random() % 4];
        const int other = near[1 + random() % (near.size() - 1)];
        const int font = random() % 4;
        const char *text = texts[random() % ARRAYSIZE(texts)];
        const int src = random() % 3 == 0 ? 0 : speaker;
        const int author = random() % 2 ? 0 : listener[random() % 4];
        /* a centre near the busy place, so characters come to stand on the edges */
        const int xc = xs + (int)(random() % 9) - 4, yc = ys + (int)(random() % 9) - 4;

        for (int k = 0; k < nconn; k++) {
            Character(listener[k]).log(font, "%s %d\n", text, round);
        }
        Character(other).log(1, "to someone without a connection\n");
        fold_told();

        game().map.area_log(Character(speaker), Character(other), xc, yc, font, "area %s %d\n", text, round);
        fold_told();
        game().map.area_log(Character(), Character(), xc, yc, 2, "%s", text);
        fold_told();
        game().map.area_log(Character(), Character(), world.chars[far[0]].x, world.chars[far[0]].y, 1, "far %d\n",
                            round);
        fold_told();
        game().map.area_sound(Character(speaker), Character(), xc, yc, 1 + round % 20);
        fold_told();
        game().map.area_sound(Character(), Character(other), xc + 3, yc - 2, 7);
        fold_told();

        game().announcer.staff(font, "staff %s %d\n", text, round);
        fold_told();
        game().announcer.imps(font, "imp %s %d\n", text, round);
        fold_told();
        game().announcer.admins(Character(src), "admin %s %d\n", text, round);
        fold_told();
        game().announcer.announce(Character(src), Character(author), "announce %s %d\n", text, round);
        fold_told();
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-zero-length"
        game().announcer.announce(Character(src), Character(), ""); /* says nothing */
#pragma GCC diagnostic pop
        fold_told();
        game().announcer.caution(Character(src), Character(author), "caution %s %d\n", text, round);
        fold_told();

        snapshot();
        game().map.area_say(Character(speaker), xc, yc, text);
        fold_told();
        fold_changed();

        snapshot();
        game().map.area_notify(Character(speaker), Character(), xc, yc, round % 2 ? NT_SEEHIT : NT_SEE, speaker, other,
                               0, 0);
        fold_told();
        fold_changed();
        if (round % 5 == 0) {
            snapshot();
            game().map.area_notify(Character(), Character(other), xc, yc, NT_GOTMISS, speaker, 0, 0, 0);
            fold_told();
            fold_changed();
        }

        snapshot();
        Character(other).notify(round % 3 ? NT_GOTHIT : NT_GOTMISS, speaker, 5, 0, 0);
        fold_told();
        fold_changed();

        /* a call for help: three helpers (code 3) or all of them */
        snapshot();
        const int caller = near[1 + random() % (near.size() - 1)];
        const int code = round % 2 ? 3 : 7;
        world.chars[caller].data[NPD_SHOUTCODE] = code;
        for (size_t i = 0; i < near.size(); i += 2) {
            world.chars[near[i]].data[NPD_HELPCODE] = code;
        }
        world.chars[far[1]].data[NPD_HELPCODE] = code;
        snapshot();
        Character(caller).as_npc().call_for_help(); /* NT_SHOUT with its code and position */
        fold_told();
        fold_changed();
    }

    /* the edges of the areas: centres exactly on and just past them */
    link();
    for (int k = 0; k < 4; k++) {
        world.chars[listener[k]].flags &= ~mask;
    }
    const int lx = world.chars[listener[0]].x, ly = world.chars[listener[0]].y;
    const int edges[][2] = {{12, 0},   {-12, 0}, {0, 12}, {0, -12}, {13, 0}, {-13, 0}, {0, 13}, {0, -13}, {12, -12},
                            {-13, 13}, {8, 0},   {-8, 0}, {0, 8},   {0, -8}, {9, 0},   {0, -9}, {-9, 9},  {8, 8}};
    for (const auto &e : edges) {
        game().map.area_log(Character(), Character(), lx + e[0], ly + e[1], 1, "edge %d %d\n", e[0], e[1]);
        fold_told();
        game().map.area_sound(Character(), Character(), lx + e[0], ly + e[1], 3);
        fold_told();
    }
    /* a player told it was missed takes the sender as its attacker (Character::notify) */
    const int target = listener[1];
    world.chars[target].flags |= CF_PLAYER;
    world.chars[target].stunned = 0;
    for (const auto &e : edges) {
        world.chars[target].attack_cn = 0;
        world.chars[target].data[CHD_FIGHTBACK] = 0;
        world.chars[target].misc_action = 0;
        game().map.area_notify(Character(), Character(), world.chars[target].x + e[0], world.chars[target].y + e[1],
                               NT_GOTMISS, near[1], 0, 0, 0);
        d.add(world.chars[target].attack_cn);
        fold_told();
    }

    for (int k = 0; k < nconn; k++) {
        world.chars[listener[k]] = saved[k];
        Connection &c = game().net.connection(first_nr + k);
        c.usnr = 0;
        c.sock = 0;
        c.tptr = 0;
        if (own_buffers[k]) {
            free(c.tbuf);
            free(c.obuf);
            c.tbuf = c.obuf = nullptr;
        }
    }
    CHECK(d.h == 8942656715118401207ULL);
}

TEST_CASE("rules: recomputing a character's values from base, worn items and spells")
{
    OpenWorld w;
    Digest d;
    Rng r(0x5eed1234);
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    bool own_buffers = !c.tbuf;

    ensure_see_map();
    game().item_pool.init();
    srandom(17);
    if (own_buffers) {
        c.allocate();
    }
    c.sock = 1000000; /* "connected": nothing here reads or writes it */

    std::vector<int> who; /* the players, logged out in the test world, then active NPCs */
    for (int cn = 1; cn < MAXCHARS && who.size() < 12; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            who.push_back(cn);
        }
    }
    REQUIRE(who.size() >= 2);
    std::vector<int> npcs = chars_where(is_npc, 160);
    REQUIRE(npcs.size() >= 100);
    who.insert(who.end(), npcs.begin(), npcs.end());

    const int spell_temps[] = {SK_STUN,  SK_WARCRY_STUN, IT_INFRA_GREEN, IT_INFRA_RED, IT_INFRA_BLUE, IT_INFRA_BROWN,
                               SK_BLESS, SK_PROTECT,     SK_MSHIELD,     SK_ENHANCE,   IT_BLUEPILL,   SK_RECALL};
    const int infra[] = {IT_INFRA_GREEN, IT_INFRA_RED, IT_INFRA_BLUE, IT_INFRA_BROWN};
    int next_item = STATS_ITEM1;
    int nomagic_fail = 0, nomagic_back = 0, infra_on = 0, infra_off = 0, lights = 0;

    std::string err = capture_stderr([&] {
        for (int cn : who) {
            struct character &ch = world.chars[cn];
            bool player_char = (ch.flags & CF_PLAYER) != 0;
            int m = ch.x + ch.y * MAPX;
            int oldplayer = ch.player;

            if (player_char) {
                ch.player = nr;
                c.usnr = cn;
            }
            for (int round = 0; round < (player_char ? 40 : 6); round++) {
                c.tptr = 0;
                next_item = STATS_ITEM1 + (cn % 64) * 26;
                /* worn: keep, clear or replace each slot */
                for (int n = 0; n < 20; n++) {
                    int k = r.next(4);
                    if (k == 0) {
                        ch.worn[n] = 0;
                    } else if (k == 1) {
                        int in = next_item++;
                        int t = r.next(12) == 0 ? (r.next(2) ? 466 : 481) : r.range(1, 400);
                        craft_item(in, r, t, IF_TAKE);
                        world.items[in].carried = cn;
                        ch.worn[n] = in;
                    }
                }
                /* spells: none, a few, or all four infrared potions */
                for (int n = 0; n < 20; n++) {
                    ch.spell[n] = 0;
                }
                int ns = r.next(3) == 0 ? 0 : r.range(1, 5);
                bool all_infra = r.next(4) == 0;
                int first_slot = r.next(20);
                for (int n = 0; n < ns + (all_infra ? 4 : 0); n++) {
                    int in = next_item++;
                    int t = n >= ns ? infra[n - ns] : spell_temps[r.next(12)];
                    craft_item(in, r, t, IF_SPELL);
                    world.items[in].carried = cn;
                    ch.spell[(first_slot + n) % 20] = in;
                }
                /* flags, mode, bonuses, base values and the tile */
                unsigned long long keep =
                        ch.flags & ~(CF_NOMAGIC | CF_GOD | CF_INFRARED | CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG);
                ch.flags = keep | (r.next(3) == 0 ? CF_NOMAGIC : 0) | (r.next(5) == 0 ? CF_GOD : 0) |
                           (r.next(2) ? CF_INFRARED : 0) | (r.next(3) == 0 ? CF_NOHPREG : 0);
                ch.mode = r.next(4);
                ch.speed_mod = r.range(-8, 8);
                ch.armor_bonus = r.next(3) ? 0 : r.range(0, 255);
                ch.weapon_bonus = r.next(3) ? 0 : r.range(0, 255);
                ch.gethit_bonus = r.next(3) ? 0 : r.range(0, 255);
                ch.light_bonus = r.next(3) ? 0 : r.range(0, 255);
                if (r.next(3) == 0) {
                    for (int z = 0; z < 5; z++) {
                        ch.attrib[z][0] = r.range(0, 255);
                        ch.attrib[z][1] = r.range(0, 255);
                    }
                    ch.hp[0] = r.range(0, 1200);
                    ch.end[1] = r.range(0, 600);
                    ch.mana[0] = r.range(0, 1200);
                    for (int z = 0; z < 50; z += 3) {
                        ch.skill[z][0] = r.range(0, 255);
                    }
                }
                ch.a_hp = r.range(0, 1100000);
                ch.a_end = r.range(0, 1100000);
                ch.a_mana = r.range(0, 1100000);
                bool nomagic_tile = r.next(3) == 0;
                unsigned long long tile_flags = world.map[m].flags;
                if (nomagic_tile) {
                    world.map[m].flags |= MF_NOMAGIC;
                }
                unsigned long long before = ch.flags;
                int oldlight = ch.light;

                Character(cn).recompute();

                world.map[m].flags = tile_flags;
                nomagic_fail += !(before & CF_NOMAGIC) && (ch.flags & CF_NOMAGIC);
                nomagic_back += (before & CF_NOMAGIC) && !(ch.flags & CF_NOMAGIC);
                infra_on += !(before & CF_INFRARED) && (ch.flags & CF_INFRARED);
                infra_off += (before & CF_INFRARED) && !(ch.flags & CF_INFRARED);
                lights += oldlight != ch.light;
                fold_bytes(d, &ch, sizeof(ch));
                for (int n = 0; n < 20; n++) {
                    if (ch.spell[n]) {
                        d.add(world.items[ch.spell[n]].used);
                    }
                }
                d.add(world.map[m].light);
                for (int i = 0; i + 16 <= c.tptr; i += 16) {
                    for (int k = 0; k < 16; k++) {
                        d.add(c.tbuf[i + k]);
                    }
                }
            }
            if (player_char) {
                ch.player = oldplayer;
            }
        }
    });
    d.add((long long)std::hash<std::string>()(err));
    for (int in = STATS_ITEM1; in < STATS_ITEM1 + 64 * 26; in++) {
        world.items[in].used = USE_EMPTY;
    }
    c.usnr = 0;
    c.sock = 0;
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    MESSAGE("nomagic fail/back ", nomagic_fail, "/", nomagic_back, ", infrared on/off ", infra_on, "/", infra_off,
            ", light changes ", lights);
    CHECK(nomagic_fail > 10);
    CHECK(nomagic_back > 10);
    CHECK(infra_on > 3);
    CHECK(infra_off > 3);
    CHECK(lights > 50);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 3156507989602601135ULL);
}

TEST_CASE("rules: regenerating, tiring and spells running out, tick by tick")
{
    OpenWorld w;
    Digest d;
    Rng r(0xfeed777);
    const int nr = MAXPLAYER - 1;
    Connection &c = game().net.connection(nr);
    bool own_buffers = !c.tbuf;

    ensure_see_map();
    game().item_pool.init();
    srandom(23);
    if (own_buffers) {
        c.allocate();
    }
    c.sock = 1000000; /* "connected": nothing here reads or writes it */

    /* the players (logged out in the test world: no item ageing, which keeps a
       static clock), then active NPCs */
    std::vector<int> who;
    for (int cn = 1; cn < MAXCHARS && who.size() < 12; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            who.push_back(cn);
        }
    }
    REQUIRE(who.size() >= 2);
    const int master = who[0];
    std::vector<int> npcs = chars_where(is_npc, 160);
    REQUIRE(npcs.size() >= 100);
    who.insert(who.end(), npcs.begin(), npcs.end());

    const int spell_temps[] = {SK_MSHIELD, SK_RECALL, IT_BLUEPILL, SK_BLESS, SK_PROTECT, SK_ENHANCE, SK_STUN, 0};
    int kills = 0, exhausted = 0, recalls = 0, warnings = 0, permspells_out = 0, rounds = 0;

    std::string err = capture_stderr([&] {
        for (int cn : who) {
            struct character &ch = world.chars[cn];
            bool player_char = (ch.flags & CF_PLAYER) != 0;
            int oldplayer = ch.player;
            int oldtemp = ch.temp;

            for (int round = 0; round < (player_char ? 60 : 12); round++) {
                if (ch.used == USE_EMPTY || (ch.flags & CF_BODY)) {
                    break; /* killed: the tick leaves bodies alone */
                }
                rounds++;
                int m = ch.x + ch.y * MAPX;
                /* a companion whose master is a player says its spell runs out:
                   it hears itself through the test connection */
                bool companion = !player_char && round % 4 == 1;
                bool may_die = !player_char && !companion && r.next(3) == 0;
                if (player_char || companion) {
                    ch.player = nr;
                    c.usnr = cn;
                }
                if (companion) {
                    ch.temp = CT_COMPANION;
                    ch.data[CHD_MASTER] = master;
                }
                c.tptr = 0;

                /* the moon */
                world.globals->newmoon = r.next(4) == 0;
                world.globals->fullmoon = r.next(4) == 0;
                world.globals->flags = (world.globals->flags & ~GF_MAYHEM) | (r.next(5) == 0 ? GF_MAYHEM : 0);

                /* what the character is doing, and how */
                ch.status = r.next(196);
                ch.status2 = r.next(8);
                ch.mode = r.next(3);
                ch.stunned = r.next(6) == 0;
                unsigned long long keep = ch.flags & ~(CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG | CF_UNDEAD | CF_STONED);
                ch.flags = keep | (r.next(4) == 0 ? CF_NOHPREG : 0) | (r.next(4) == 0 ? CF_NOENDREG : 0) |
                           (r.next(4) == 0 ? CF_NOMANAREG : 0) | (r.next(6) == 0 ? CF_UNDEAD : 0) |
                           (r.next(25) == 0 ? CF_STONED : 0);
                for (int sk : {SK_REST, SK_REGEN, SK_MEDIT}) {
                    ch.skill[sk][0] = r.next(3) ? r.range(1, 120) : 0;
                    ch.skill[sk][5] = r.range(0, 250);
                }
                ch.hp[5] = r.range(10, 999);
                ch.end[5] = r.range(10, 999);
                ch.mana[5] = r.range(10, 999);
                ch.a_hp = may_die ? r.range(0, 4000) : r.range(ch.hp[5] * 500 + 2000, ch.hp[5] * 1100);
                ch.a_end = r.next(3) == 0 ? r.range(0, 3000) : r.range(0, ch.end[5] * 1100);
                ch.a_mana = r.next(3) == 0 ? r.range(0, 3000) : r.range(0, ch.mana[5] * 1100);
                if (!may_die && r.next(4) == 0) { /* just below "awake": a_hp < hp[5] * 900 */
                    ch.a_hp = ch.hp[5] * 900 - r.range(0, ch.hp[5] * 2);
                }
                if (r.next(5) == 0) { /* "exhausted" is a_end < 1500 */
                    ch.a_end = r.range(1498, 1502);
                }
                ch.escape_timer = r.next(3);
                ch.data[CHD_AWAKE] = 0;

                /* an amulet of ankh, or not */
                int next_item = STATS_ITEM1 + (cn % 64) * 26;
                if (r.next(3) == 0) {
                    int in = next_item++;
                    craft_item(in, r, IT_ANKHAMULET, IF_TAKE);
                    world.items[in].carried = cn;
                    ch.worn[WN_NECK] = in;
                } else if (ch.worn[WN_NECK] >= (unsigned)STATS_ITEM1) {
                    ch.worn[WN_NECK] = 0;
                }

                /* spells: permanent ones that cost, timed ones about to run out or gone */
                for (int n = 0; n < 20; n++) {
                    ch.spell[n] = 0;
                }
                int ns = r.next(4) == 0 ? 0 : r.range(1, 6);
                int first_slot = r.next(20);
                for (int n = 0; n < ns; n++) {
                    int in = next_item++;
                    bool perm = r.next(3) == 0;
                    craft_item(in, r, spell_temps[r.next(8)], IF_SPELL | (perm ? IF_PERMSPELL : 0));
                    struct item &it = world.items[in];
                    it.carried = cn;
                    if (perm) {
                        it.hp[0] = r.next(3) == 0 ? -1 : r.range(may_die ? -3000 : -1, 50);
                        it.end[0] = r.next(3) == 0 ? -1 : r.range(-3000, 50);
                        it.mana[0] = r.next(3) == 0 ? -1 : r.range(-3000, 50);
                        it.active = 1;
                    } else {
                        int k = r.next(4);
                        it.active = k == 0 ? 1 : k == 1 ? TICKS * 30 + 1 : r.range(2, 60000);
                    }
                    if (it.temp == SK_RECALL) {
                        it.data[IDD_RECALL_X] = ch.x + r.range(-4, 4);
                        it.data[IDD_RECALL_Y] = ch.y + r.range(-4, 4);
                    }
                    ch.spell[(first_slot + n) % 20] = in;
                }

                /* the tile: under water now and then (not for NPCs that mustn't die) */
                unsigned long long tile_flags = world.map[m].flags;
                if (r.next(5) == 0 && (player_char || may_die)) {
                    world.map[m].flags |= MF_UWATER;
                }
                int mode = ch.mode;
                int px = ch.x, py = ch.y;
                int spells_before = 0;
                for (int n = 0; n < 20; n++) {
                    spells_before += ch.spell[n] != 0;
                }

                Character(cn).regenerate();

                world.map[m].flags = tile_flags;
                kills += ch.used == USE_EMPTY || (ch.flags & CF_BODY) != 0;
                exhausted += mode != 0 && ch.mode == 0;
                recalls += px != ch.x || py != ch.y;
                warnings += c.tptr > 0;
                for (int n = 0; n < 20; n++) {
                    spells_before -= ch.spell[n] != 0;
                }
                permspells_out += spells_before;
                fold_bytes(d, &ch, sizeof(ch));
                for (int in = STATS_ITEM1 + (cn % 64) * 26; in < next_item; in++) {
                    d.add(world.items[in].used);
                    d.add(world.items[in].active);
                    d.add(world.items[in].armor[1]);
                    d.add(world.items[in].power);
                }
                for (int i = 0; i + 16 <= c.tptr; i += 16) {
                    for (int k = 0; k < 16; k++) {
                        d.add(c.tbuf[i + k]);
                    }
                }
                if (companion) {
                    ch.temp = oldtemp;
                }
                if (player_char || companion) {
                    ch.player = oldplayer;
                }
            }
        }
    });
    d.add((long long)std::hash<std::string>()(err));
    for (int in = STATS_ITEM1; in < STATS_ITEM1 + 64 * 26; in++) {
        world.items[in].used = USE_EMPTY;
    }
    c.usnr = 0;
    c.sock = 0;
    c.tptr = 0;
    if (own_buffers) {
        free(c.tbuf);
        free(c.obuf);
        c.tbuf = c.obuf = nullptr;
    }
    MESSAGE("rounds ", rounds, ", killed ", kills, ", exhausted ", exhausted, ", moved by recall ", recalls,
            ", told something ", warnings, ", spells gone ", permspells_out, ", stderr bytes ", err.size());
    CHECK(kills > 10);
    CHECK(exhausted > 50);
    CHECK(recalls > 5);
    CHECK(warnings > 50);
    CHECK(err.size() > 100);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 15337752085859533925ULL);
}

TEST_CASE("rules: what regenerating does for a player, a usurped NPC, an NPC and a companion")
{
    /* the kind differences: the moon speeds only players up, only players drown and wear
       out their items, a player or usurper is told a spell runs out, a companion tells
       its master */
    OpenWorld w;
    Digest d;
    ensure_see_map();
    game().item_pool.init();
    srandom(29);

    const int litan = 1344;
    std::vector<int> npcs = chars_where(is_npc, 40);
    REQUIRE(npcs.size() >= 3);
    const int usurped = npcs[0], plain = npcs[1], companion = npcs[2];
    const int x0 = 420, y0 = 420;
    for (int yy = -6; yy <= 6; yy++) {
        for (int xx = -6; xx <= 6; xx++) {
            world.map[(x0 + xx) + (y0 + yy) * MAPX].light = 200;
        }
    }
    stand(litan, x0, y0);
    stand(usurped, x0 + 2, y0);
    stand(plain, x0, y0 + 2);
    stand(companion, x0 + 1, y0 + 1);
    world.chars[litan].used = USE_ACTIVE;
    world.chars[usurped].flags |= CF_USURP;
    world.chars[companion].temp = CT_COMPANION;
    world.chars[companion].data[CHD_MASTER] = litan;
    const int who[] = {litan, usurped, plain, companion};

    std::string err = capture_stderr([&] {
        Listener ll(MAXPLAYER - 1), lu(MAXPLAYER - 2);
        ll.attach(litan);
        lu.attach(usurped);
        auto ready = [&](int cn) {
            struct character &ch = world.chars[cn];
            ch.status = 0;
            ch.stunned = 0;
            ch.flags &= ~(unsigned long long)(CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG | CF_UNDEAD | CF_STONED);
            for (int sk : {SK_REST, SK_REGEN, SK_MEDIT}) {
                ch.skill[sk][0] = 50;
                ch.skill[sk][5] = 120;
            }
            ch.hp[5] = ch.end[5] = ch.mana[5] = 500;
            ch.a_hp = 100000;
            ch.a_end = 1000;
            ch.a_mana = 1000;
            for (int n = 0; n < MAXSPELL; n++) {
                ch.spell[n] = 0;
            }
        };
        auto fold = [&](int cn) {
            struct character &ch = world.chars[cn];
            d.add(ch.a_hp);
            d.add(ch.a_end);
            d.add(ch.a_mana);
            d.add(ch.used);
            d.add(ch.data[CHD_AWAKE]);
            for (int n = 0; n < MAXINV; n++) {
                if (unsigned int in = ch.item[n]; in && in < MAXITEM) {
                    d.add(world.items[in].current_age[0]);
                    d.add(world.items[in].current_age[1]);
                    d.add(world.items[in].damage_state);
                    d.add(world.items[in].used);
                }
            }
            ll.fold(d);
            lu.fold(d);
        };

        /* the moon: every combination */
        for (int moon = 0; moon < 8; moon++) {
            world.globals->newmoon = moon & 1;
            world.globals->fullmoon = (moon >> 1) & 1;
            world.globals->flags = (world.globals->flags & ~GF_MAYHEM) | ((moon & 4) ? GF_MAYHEM : 0);
            for (int cn : who) {
                ready(cn);
                Character(cn).regenerate();
                fold(cn);
            }
        }
        world.globals->newmoon = world.globals->fullmoon = 0;
        world.globals->flags &= ~GF_MAYHEM;

        /* items wearing out: something that ages in the backpack, active and not */
        for (int cn : who) {
            for (int used : {USE_NONACTIVE, USE_ACTIVE}) {
                ready(cn);
                Item it = Item::create(IT_HEALPOTION);
                REQUIRE(it);
                it->max_age[0] = it->max_age[1] = 50;
                it->flags |= IF_ALWAYSEXP1; /* ages in the backpack */
                it->current_age[0] = it->current_age[1] = 0;
                it->carried = cn;
                world.chars[cn].item[0] = it.nr();
                world.chars[cn].used = used;
                Character(cn).regenerate();
                fold(cn);
                world.chars[cn].used = USE_ACTIVE;
                world.chars[cn].item[0] = 0;
                it->used = USE_EMPTY;
            }
        }

        /* a spell 30 seconds from running out: one a companion mentions, one it doesn't;
           a companion of a player, then of an NPC */
        for (int master : {litan, plain}) {
            for (int temp : {SK_BLESS, SK_STUN}) {
                world.chars[companion].data[CHD_MASTER] = master;
                for (int cn : who) {
                    ready(cn);
                    Item sp = Item::create(temp);
                    REQUIRE(sp);
                    sp->active = seconds(30) + 1;
                    sp->duration = seconds(300);
                    sp->carried = cn;
                    world.chars[cn].spell[0] = sp.nr();
                    Character(cn).regenerate();
                    fold(cn);
                    world.chars[cn].spell[0] = 0;
                    sp->used = USE_EMPTY;
                }
            }
        }

        world.chars[companion].data[CHD_MASTER] = litan;

        /* drowning with regeneration: 250 hit points and what it regained, by the moon */
        for (int moon = 0; moon < 8; moon++) {
            world.globals->newmoon = moon & 1;
            world.globals->fullmoon = (moon >> 1) & 1;
            world.globals->flags = (world.globals->flags & ~GF_MAYHEM) | ((moon & 4) ? GF_MAYHEM : 0);
            for (int cn : who) {
                ready(cn);
                world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags |= MF_UWATER;
                Character(cn).regenerate();
                fold(cn);
                world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags &= ~(unsigned long long)MF_UWATER;
            }
        }
        world.globals->newmoon = world.globals->fullmoon = 0;
        world.globals->flags &= ~GF_MAYHEM;

        /* drowning: no regeneration (CF_NOHPREG), so 250 hit points a tick; 500 left
           is still alive; the player last, as it dies */
        for (int cn : {usurped, plain, companion, litan}) {
            for (int start : {751, 750, 749}) {
                if (world.chars[cn].used != USE_ACTIVE || (world.chars[cn].flags & CF_BODY)) {
                    break;
                }
                ready(cn);
                world.chars[cn].flags |= CF_NOHPREG;
                world.chars[cn].a_hp = start;
                world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags |= MF_UWATER;
                Character(cn).regenerate();
                fold(cn);
                world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags &= ~(unsigned long long)MF_UWATER;
            }
        }
    });
    CHECK(d.h == 9367390040466738688ULL);
}

TEST_CASE("rules: who sees whom and which items: invisibility, stealth, perception, light, hidden items")
{
    OpenWorld w;
    Digest d;
    Rng r(0x51647);

    ensure_see_map();

    /* invisibility levels, every flag combination */
    const unsigned long long inv_flags[] = {CF_GREATERINV, CF_GOD, CF_IMP, CF_USURP, CF_STAFF};
    int probe = first_npc();
    struct character saved = world.chars[probe];
    for (int k = 0; k < 32; k++) {
        world.chars[probe].flags = 0;
        for (int b = 0; b < 5; b++) {
            if (k & (1 << b)) {
                world.chars[probe].flags |= inv_flags[b];
            }
        }
        d.add(Character(probe).invis_level());
    }
    /* the light a character makes out */
    for (int light = 0; light < 300; light += 3) {
        for (int pc : {0, 1, 5, 9, 10, 11, 100, 150, 151, 255}) {
            for (int infra = 0; infra < 2; infra++) {
                world.chars[probe].skill[SK_PERCEPT][5] = pc;
                world.chars[probe].flags = infra ? CF_INFRARED : 0;
                d.add(Character(probe).light_seen(light));
            }
        }
    }
    world.chars[probe] = saved;

    /* lookers: players (logged out) and NPCs; the ones they look at: everyone near */
    std::vector<int> lookers;
    for (int cn = 1; cn < MAXCHARS && lookers.size() < 8; cn++) {
        if (world.chars[cn].used != USE_EMPTY && (world.chars[cn].flags & CF_PLAYER)) {
            lookers.push_back(cn);
        }
    }
    std::vector<int> npcs = chars_where(is_npc, 120);
    REQUIRE(npcs.size() == 120);
    lookers.insert(lookers.end(), npcs.begin(), npcs.end());
    std::vector<int> all = chars_where([](int cn) { return !(world.chars[cn].flags & CF_BODY); }, 3000);
    std::vector<int> loose;
    for (int in = 1; in < MAXITEM; in++) {
        if (world.items[in].used == USE_ACTIVE && !world.items[in].carried && world.items[in].x) {
            loose.push_back(in);
        }
    }
    REQUIRE(loose.size() > 1000);

    const unsigned long long look_flags[] = {CF_GREATERINV, CF_GOD, CF_IMP, CF_USURP, CF_STAFF, CF_INFRARED};
    unsigned int dl = world.globals->dlight;
    int seen = 0, unseen = 0, items_seen = 0, items_unseen = 0, near_pairs = 0;

    for (int cn : lookers) {
        struct character me = world.chars[cn];
        std::vector<int> near, near_items;
        near.push_back(cn);
        for (int co : all) {
            int dx = world.chars[co].x - me.x, dy = world.chars[co].y - me.y;
            if (co != cn && dx * dx + dy * dy <= 1100 && near.size() < 25) {
                near.push_back(co);
            }
        }
        for (int in : loose) {
            int dx = world.items[in].x - me.x, dy = world.items[in].y - me.y;
            if (dx * dx + dy * dy <= 1100 && near_items.size() < 15) {
                near_items.push_back(in);
            }
        }
        near_pairs += (int)near.size();
        for (int round = 0; round < 4; round++) {
            world.chars[cn].flags = me.flags & ~(CF_GREATERINV | CF_GOD | CF_IMP | CF_USURP | CF_STAFF | CF_INFRARED);
            for (unsigned long long f : look_flags) {
                if (r.next(6) == 0) {
                    world.chars[cn].flags |= f;
                }
            }
            world.chars[cn].skill[SK_PERCEPT][5] = r.next(3) ? r.range(0, 255) : r.range(0, 12);
            world.globals->dlight = r.next(3) ? r.range(0, 256) : 0;
            for (int co : near) {
                struct character them = world.chars[co];
                int m = them.x + them.y * MAPX;
                int tile_light = world.map[m].light;
                if (co != cn) {
                    if (r.next(4) == 0) {
                        world.chars[co].flags |= CF_INVISIBLE;
                    }
                    if (r.next(5) == 0) {
                        world.chars[co].flags |= inv_flags[r.next(5)];
                    }
                    if (r.next(20) == 0) {
                        world.chars[co].flags |= CF_BODY;
                    }
                    if (r.next(20) == 0) {
                        world.chars[co].used = USE_NONACTIVE;
                    }
                    world.chars[co].mode = r.next(3);
                    world.chars[co].skill[SK_STEALTH][5] = r.next(2) ? r.range(0, 255) : 0;
                    world.map[m].light = r.next(3) ? r.range(0, 100) : 0;
                }
                int v = Character(cn).sees(Character(co));
                d.add(v);
                v ? seen++ : unseen++;
                world.chars[co] = them;
                world.map[m].light = tile_light;
            }
            for (int in : near_items) {
                struct item it = world.items[in];
                int m = it.x + it.y * MAPX;
                int tile_light = world.map[m].light;
                if (r.next(3) == 0) {
                    world.items[in].flags |= IF_HIDDEN;
                    world.items[in].data[IDD_HIDDEN_DIFFICULTY] = r.range(0, 150);
                }
                if (r.next(15) == 0) {
                    world.items[in].used = USE_EMPTY;
                }
                world.map[m].light = r.next(3) ? r.range(0, 100) : 0;
                int v = Character(cn).sees(Item(in));
                d.add(v);
                v ? items_seen++ : items_unseen++;
                world.items[in] = it;
                world.map[m].light = tile_light;
            }
        }
        world.chars[cn] = me;
    }
    world.globals->dlight = dl;
    MESSAGE("pairs ", near_pairs, ", seen/unseen ", seen, "/", unseen, ", items seen/unseen ", items_seen, "/",
            items_unseen);
    CHECK(seen > 500);
    CHECK(unseen > 500);
    CHECK(items_seen > 300);
    CHECK(items_unseen > 300);
    MESSAGE("digest ", d.h);
    CHECK(d.h == 12551290838974846436ULL);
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
    CHECK(d.h == 12640339547519785268ULL);
}

/* relighting around light sources the world has none of: strength 1, and
   next to the map's edges (remove_lights / add_lights relight a square cut
   at the edges) */
TEST_CASE("rules: the map: relighting around weak lights and at the edges")
{
    OpenWorld w;
    srandom(11);
    Digest d;

    auto fold_area = [&](int x, int y, int r) {
        for (int yy = max(0, y - r); yy <= min(MAPY - 1, y + r); yy++) {
            for (int xx = max(0, x - r); xx <= min(MAPX - 1, x + r); xx++) {
                int m = xx + yy * MAPX;
                d.add(world.map[m].light);
                d.add(world.map[m].dlight);
            }
        }
    };

    Item lamp = Item::create(IT_BLANK);
    REQUIRE(lamp);
    const int cn = 1;
    const int at[] = {1, 2, 3, 4, MAPX / 2, MAPX - 5, MAPX - 4, MAPX - 3, MAPX - 2};
    for (int x : at) {
        for (int y : at) {
            for (int v : {1, 2, 50, -1, -2, -50}) { /* negative: lit when active (v < 0) */
                int m = x + y * MAPX;
                bool active = v < 0;
                v = active ? -v : v;
                unsigned int old_it = world.map[m].it, old_ch = world.map[m].ch;
                /* a lit item here, unlit or active, and a character with a light next to it */
                world.map[m].it = lamp.nr();
                lamp->light[0] = (short)v;
                lamp->light[1] = (short)v;
                lamp->active = active;
                int m2 = (x < MAPX / 2 ? m + 1 : m - 1);
                unsigned int old_ch2 = world.map[m2].ch;
                world.map[m2].ch = cn;
                world.chars[cn].light = (unsigned char)v;
                game().map.add_lights(x, y);
                fold_area(x, y, LIGHTDIST + 1);
                game().map.remove_lights(x, y);
                fold_area(x, y, LIGHTDIST + 1);
                world.map[m].it = old_it;
                world.map[m].ch = old_ch;
                world.map[m2].ch = old_ch2;
            }
        }
    }

    MESSAGE("edge lights digest ", d.h);
    CHECK(d.h == 14826249592966779045ULL);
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
