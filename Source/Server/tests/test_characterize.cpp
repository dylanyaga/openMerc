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
#include "core/funcs.h"
#include "app/game.h"
#include "app/console.h"

namespace {

/* FNV-1a over ints */
struct Digest {
    unsigned long long h = 0xcbf29ce484222325ULL;

    void add(long long x)
    {
        for (int i = 0; i < 8; i++) {
            h = (h ^ ((unsigned long long)x >> (8 * i) & 0xff)) * 0x100000001b3ULL;
        }
    }
};

/* the characters of a kind in the test world, in number order */
std::vector<int> chars_where(bool (*pred)(int cn), size_t limit)
{
    std::vector<int> out;

    for (int cn = 1; cn < MAXCHARS && out.size() < limit; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && pred(cn)) {
            out.push_back(cn);
        }
    }
    return out;
}

/* can_see()'s per-character cache, which init_world() allocates in the server */
void ensure_see_map(void)
{
    if (!see) {
        see = (struct see_map *)calloc(MAXCHARS, sizeof(struct see_map));
    }
    memset(see, 0, sizeof(struct see_map) * MAXCHARS);
}

bool is_npc(int cn)
{
    return !(world.chars[cn].flags & (CF_PLAYER | CF_BODY));
}

std::vector<int> items_in_world(size_t limit)
{
    std::vector<int> out;

    for (int in = 1; in < MAXITEM && out.size() < limit; in++) {
        if (world.items[in].used == USE_ACTIVE) {
            out.push_back(in);
        }
    }
    return out;
}

} // namespace

TEST_CASE("rules: ranks and the experience needed for them")
{
    Digest d;

    for (int v = 0; v < 20000000; v += 997) {
        d.add(points2rank(v));
    }
    for (int v = 0; v < 2000000; v += 31) {
        d.add(points_tolevel(v));
    }
    CHECK(d.h == 0xec5fed41c408f9c3ULL);
}

TEST_CASE("rules: the cost of raising attributes, hitpoints, endurance, mana and skills")
{
    Digest d;

    for (int v = 0; v < 130; v++) {
        for (int diff = 1; diff <= 4; diff++) {
            d.add(attrib_needed(v, diff));
            d.add(hp_needed(v, diff));
            d.add(end_needed(v, diff));
            d.add(mana_needed(v, diff));
            d.add(skill_needed(v, diff));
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
            d.add(rankdiff(cn, co));
            d.add(absrankdiff(cn, co));
            d.add(in_attackrange(cn, co));
            d.add(in_grouprange(cn, co));
            d.add(scale_exps(cn, co, 1000));
            d.add(isgroup(cn, co));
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
            d.add(do_char_can_see(cn, co));
        }
        int x = world.chars[cn].x, y = world.chars[cn].y;
        for (int dx = -6; dx <= 6; dx += 2) {
            for (int dy = -6; dy <= 6; dy += 2) {
                d.add(can_see(cn, x, y, x + dx, y + dy, 15));
                d.add(can_go(x, y, x + dx, y + dy));
            }
        }
        d.add(get_fight_skill(cn));
        d.add(do_char_score(cn));
    }
    CHECK(d.h == 0x0523c63aeae2199bULL);
}

TEST_CASE("rules: item values, depot costs and ageing")
{
    OpenWorld w;
    std::vector<int> items = items_in_world(3000);
    Digest d;

    REQUIRE(items.size() == 3000);
    for (int in : items) {
        d.add(do_item_value(in));
        d.add(do_depot_cost(in));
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
                d.add(do_hurt(cn, co, dam, 0));
                d.add(world.chars[co].a_hp);
                d.add(world.chars[co].used);
            }
            d.add(do_hurt(cn, co, 50, 1)); /* damage of type 1 (magic) */
            d.add(do_hurt(cn, co, 50, 2));
            d.add(world.chars[co].a_hp);
            do_give_exp(cn, 500, 0, -1);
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
                d.add(do_raise_attrib(cn, n));
            }
            d.add(do_raise_hp(cn));
            d.add(do_raise_end(cn));
            d.add(do_raise_mana(cn));
            for (int n = 0; n < 50; n++) {
                d.add(do_raise_skill(cn, n));
            }
        }
        d.add(do_lower_hp(cn));
        d.add(do_lower_mana(cn));
        do_update_char(cn);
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
        int in = god_create_item(temp);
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
            god_add_ban(god, co);
            break;
        case 1:
            d.add(ban_address("Console", addr, msg));
            break;
        case 2:
            d.add(ban_character("Console", co, msg));
            break;
        case 3:
            god_del_ban(god, (round * 7) % (game().bans.size() + 1));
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
            god_add_ban(god, co);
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
    int cn = first_npc();
    char good[] = "nice weather today", bad[] = "you asshole";

    game().names.load_words();
    world.chars[cn].flags &= ~CF_SHUTUP;
    world.chars[cn].data[CHD_BADWORDS] = 0;
    for (int n = 0; n < 12; n++) {
        player_analyser(cn, (n % 3) ? bad : good);
        d.add(world.chars[cn].data[CHD_BADWORDS]);
        d.add(!!(world.chars[cn].flags & CF_SHUTUP));
    }
    CHECK(d.h == 0xbceaf2531179a370ULL);
}
