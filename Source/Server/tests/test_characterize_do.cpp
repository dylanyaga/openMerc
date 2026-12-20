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
 * Characterisation test for the things players do by command (game/characters/do.cpp):
 * saying (the say count, the creator password, Skua!/Purple!, client log
 * lines, # and / commands, shut-up, under water with and without a blue
 * pill, faked "Name: \"" lines, bad words), shouting (exhaustion, shut-up,
 * invisible, the ignore lists, no-shout, gods, guards), #afk, the group
 * list, character numbers and names as arguments, NPC sayings with sounds,
 * #seen (every kind of asker and target, dates days apart) and
 * #spellignore. What the speaker and the listeners are told, the
 * speaker's and listeners' records, results and the log lines are folded
 * into a digest. Each round starts from the same records. Recorded on the
 * code before do.cpp moved onto the handles; see test_characterize.cpp for
 * the idea.
 */
#include "testutil.h"

#include <crypt.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "game/characters/character_rules.h"
#include "app/game.h"
#include "app/app.h"
#include "game/characters/do.h"
#include "game/npc/driver.h"

#include "characterize.h"

namespace {

const int dorun = 1, litan = 1352;

void lift(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (m >= 0 && m < MAPX * MAPY && world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

/* the log's lines without their time stamps */

/* a lit stretch of open ground well inside the map with nobody near */
int quiet_spot(void)
{
    for (int y = 120; y < MAPY - 120; y += 3) {
        for (int x = 120; x < MAPX - 120; x += 3) {
            bool ok = true;
            for (int dy = -14; dy <= 14 && ok; dy++) {
                for (int dx = -14; dx <= 14 && ok; dx++) {
                    int m = (x + dx) + (y + dy) * MAPX;
                    if (world.map[m].ch || world.map[m].to_ch) {
                        ok = false;
                    }
                }
            }
            for (int dy = -1; dy <= 1 && ok; dy++) {
                for (int dx = -1; dx <= 5 && ok; dx++) {
                    int m = (x + dx) + (y + dy) * MAPX;
                    if (!free_tile(m) || (world.map[m].flags & MF_UWATER)) {
                        ok = false;
                    }
                }
            }
            if (ok) {
                return x + y * MAPX;
            }
        }
    }
    FAIL("no quiet spot");
    return 0;
}

/* the test's people: the speaker Dorun, the listener Tomtane, an NPC who
   listens (through a fake connection, as a usurped body or a guard would)
   and one who doesn't */
struct Scene {
    OpenWorld w;
    std::string log_file;
    int spot = 0, npc = 0, other_npc = 0;
    struct character saved[4];
    int who[4];

    explicit Scene(int seed)
    {
        srandom(seed);
        game().item_pool.init();
        game().pathfinder.init();
        ensure_see_map();
        game().riddles.init();
        game().clock.set_mode(Clock::Mode::simulated);
        log_file = (w.dir.path / "do.log").string();
        write_file("badwords.txt", "zonk\n");
        game().names.load_words();

        std::vector<int> npcs = chars_where(is_npc, 400);
        REQUIRE(npcs.size() > 300);
        npc = npcs[150];
        other_npc = npcs[300];
        spot = quiet_spot();
        lift(dorun);
        lift(litan);
        lift(npc);
        lift(other_npc);
        stand_on(dorun, spot);
        stand_on(litan, spot + 2);
        stand_on(npc, spot + 4);
        stand_on(other_npc, spot + MAPX);
        for (int cn : {dorun, litan, npc, other_npc}) {
            world.chars[cn].flags &= ~(CF_GOD | CF_IMP | CF_STAFF | CF_INVISIBLE | CF_SHUTUP | CF_NOSHOUT | CF_USURP |
                                       CF_CREATOR | CF_GREATERGOD);
            set_old_slot(world.chars[cn], 'a', 71, 0);
            for (int n = 30; n < 59; n++) {
                set_old_slot(world.chars[cn], 'a', n, 0);
            }
        }
        who[0] = dorun;
        who[1] = litan;
        who[2] = npc;
        who[3] = other_npc;
        for (int k = 0; k < 4; k++) {
            saved[k] = world.chars[who[k]];
        }
    }
    void restore(void)
    {
        for (int k = 0; k < 4; k++) {
            lift(who[k]);
        }
        for (int k = 0; k < 4; k++) {
            int linked = world.chars[who[k]].connection; /* a Listener's link stays */
            world.chars[who[k]] = saved[k];
            world.chars[who[k]].connection = linked;
            int m = world.chars[who[k]].x + world.chars[who[k]].y * MAPX;
            world.map[m].ch = who[k];
        }
    }
    void fold_people(Digest &d)
    {
        for (int k = 0; k < 4; k++) {
            fold_char(d, who[k]);
        }
    }
};

/* a speaker kind: flags set on the speaker, and whether it is an NPC */
const unsigned long long speaker_flags[] = {
        0, CF_INVISIBLE, CF_SHUTUP, CF_GOD, CF_IMP, CF_STAFF, CF_GOD | CF_INVISIBLE, CF_NOSHOUT,
};

/* f in a fresh scene with the log on a file; then the log's lines */
template <class F> void in_scene(Digest &d, int seed, F f)
{
    Scene s(seed);
    {
        LogTo log(s.log_file);
        f(s);
        s.restore();
    }
    fold_log_lines(d, s.log_file);
}

} // namespace

TEST_CASE("characterize: saying things")
{
    Digest d;
    in_scene(d, 71, [&](Scene &s) {
        Listener l_dorun(MAXPLAYER - 1), l_litan(MAXPLAYER - 2), l_npc(MAXPLAYER - 3);
        l_dorun.attach(dorun);
        l_litan.attach(litan);
        l_npc.attach(s.npc);
        Rng r(0x5a7);
        int water = tile_with(MF_UWATER);
        REQUIRE(water);

        const char *const texts[] = {
                "hello there",
                "Skua!",
                "Purple!",
                "skua!",
                "Skua! ",
                "help",
                "help me",
                "|client log line",
                "|",
                "#afk gone fishing",
                "/spellignore",
                "#seen Tomtane",
                "Tomtane: \"I am a fake",
                "Ab: \"x",
                "Ab:\"x",
                "Ab: x\"",
                "A1: \"x",
                "x Bob: \"hi\"",
                ":\"",
                "Bob Bob: \"x",
                "B: \"",
                "Bo:  \"x",
                ":: \"x",
                "A  \"x",
                "open sesame",
                "open sesam",
                "you zonk",
                "",
                "#",
                "a fairly long sentence that goes on and on, well past the thirty characters of a name and more",
        };
        const int speakers = 6; /* player, invisible, shut-up, god, usurped NPC, plain NPC */
        char hash[200] = "";

        for (int pass = 0; pass < 2; pass++) {
            if (pass == 1) {
                /* the creator password configured */
                snprintf(hash, sizeof(hash), "%s", crypt("open sesame", "$6$testsalt$"));
                write_file("server.conf", std::string("god_password_hash = ") + hash + "\n");
                REQUIRE(app().config.load("server.conf") == 0);
            }
            for (int kind = 0; kind < speakers; kind++) {
                for (const char *t : texts) {
                    for (int variant = 0; variant < 3; variant++) {
                        s.restore();
                        int cn = dorun;
                        if (kind == 1) {
                            world.chars[cn].flags |= CF_INVISIBLE;
                        } else if (kind == 2) {
                            world.chars[cn].flags |= CF_SHUTUP;
                        } else if (kind == 3) {
                            world.chars[cn].flags |= CF_GOD;
                        } else if (kind == 4) {
                            cn = s.npc;
                            world.chars[cn].flags |= CF_USURP;
                        } else if (kind == 5) {
                            cn = s.npc;
                        }
                        const int luck[] = {0, 100, 101, 300};
                        world.chars[cn].luck = luck[r.next(4)];
                        if (r.next(2)) {
                            world.chars[cn].kindred |= KIN_PURPLE;
                        } else {
                            world.chars[cn].kindred &= ~KIN_PURPLE;
                        }
                        int fill = r.next(4);
                        const int hp_fill[] = {50, 199, 200, 900};
                        world.chars[cn].a_hp = world.chars[cn].hp[ST_TOTAL] * hp_fill[fill];
                        world.chars[cn].a_end = world.chars[cn].end[ST_TOTAL] * (fill == 2 ? 50 : 200);
                        if (r.next(2)) {
                            world.chars[cn].mana[ST_TOTAL] = 40; /* a gain of 50-150 mana reaches the maximum */
                        }
                        world.chars[cn].a_mana = world.chars[cn].mana[ST_TOTAL] * hp_fill[r.next(4)];
                        const int says[] = {0, MAXSAY - CNTSAY, MAXSAY - CNTSAY + 1, MAXSAY};
                        set_old_slot(world.chars[cn], 'a', 71, says[r.next(4)]);
                        const int bad[] = {0, TICKS * 25, TICKS * 40, TICKS * 75};
                        set_old_slot(world.chars[cn], 'a', 72, bad[r.next(4)]);
                        int moved_from = 0;
                        if (variant == 2) {
                            /* under water, maybe with a blue pill among the spells */
                            moved_from = world.chars[cn].x + world.chars[cn].y * MAPX;
                            lift(cn);
                            stand_on(cn, water);
                            for (int n = 0; n < 20; n++) {
                                world.chars[cn].spell[n] = 0;
                            }
                            if (r.next(2)) {
                                /* some other spell first, which isn't a pill */
                                int other = STATS_ITEM1 + 2;
                                craft_item(other, r, IT_GREENPILL + 1, 0);
                                world.chars[cn].spell[r.next(3)] = other;
                            }
                            if (r.next(2)) {
                                int in = STATS_ITEM1 + 1;
                                craft_item(in, r, IT_GREENPILL, 0);
                                world.chars[cn].spell[r.range(3, 19)] = in;
                            }
                        }
                        char buf[300];
                        snprintf(buf, sizeof(buf), "%s", t);
                        Character(cn).say(buf);
                        if (moved_from) {
                            lift(cn);
                            world.map[moved_from].ch = cn;
                        }
                        d.add(kind * 1000 + variant);
                        l_dorun.fold(d);
                        l_litan.fold(d);
                        l_npc.fold(d);
                        s.fold_people(d);
                        world.items[STATS_ITEM1 + 1].used = USE_EMPTY;
                        world.items[STATS_ITEM1 + 2].used = USE_EMPTY;
                    }
                }
            }
        }

        /* Skua! and Purple!: every luck around the limit, both kindreds,
           hit points, endurance and mana around the limits */
        for (const char *t : {"Skua!", "Purple!"}) {
            for (int luck : {100, 101, 102}) {
                for (int purple = 0; purple < 2; purple++) {
                    for (int fill : {199, 200, 990}) {
                        s.restore();
                        world.chars[dorun].luck = luck;
                        world.chars[dorun].kindred = purple ? KIN_PURPLE : 0;
                        world.chars[dorun].a_hp = world.chars[dorun].hp[ST_TOTAL] * fill;
                        world.chars[dorun].a_end = world.chars[dorun].end[ST_TOTAL] * fill;
                        world.chars[dorun].a_mana = world.chars[dorun].mana[ST_TOTAL] * fill;
                        char buf[20];
                        snprintf(buf, sizeof(buf), "%s", t);
                        Character(dorun).say(buf);
                        l_dorun.fold(d);
                        l_litan.fold(d);
                        l_npc.fold(d);
                        fold_char(d, dorun);
                    }
                }
            }
        }
    });
    CHECK(d.h == 10839371084530496718ULL);
}

TEST_CASE("characterize: shouting")
{
    Digest d;
    in_scene(d, 72, [&](Scene &s) {
        Listener l_dorun(MAXPLAYER - 1), l_litan(MAXPLAYER - 2), l_npc(MAXPLAYER - 3), l_far(MAXPLAYER - 4);
        l_dorun.attach(dorun);
        l_litan.attach(litan);
        l_npc.attach(s.npc);
        l_far.attach(s.other_npc);
        Rng r(0x540);

        for (int round = 0; round < 600; round++) {
            s.restore();
            int cn = r.next(5) ? dorun : s.npc;
            world.chars[cn].flags |= speaker_flags[r.next(ARRAYSIZE(speaker_flags))];
            const int end[] = {0, 49999, 50000, 60000, 200000};
            world.chars[cn].a_end = end[r.next(5)];
            if (cn == s.npc && r.next(2)) {
                world.chars[cn].flags |= CF_PLAYER;
            }
            /* the listeners: no-shout, ignore lists, guards, usurped NPCs */
            for (int co : {litan, s.npc, s.other_npc}) {
                if (co == cn) {
                    continue;
                }
                if (r.next(4) == 0) {
                    world.chars[co].flags |= CF_NOSHOUT;
                }
                if (r.next(4) == 0) {
                    {
                        const int value = cn;
                        set_old_slot(world.chars[co], 'a', r.range(29, 39), value);
                    }
                }
                if (r.next(4) == 0) {
                    {
                        const int value = cn;
                        set_old_slot(world.chars[co], 'a', r.range(49, 59), value);
                    }
                }
                if (co != litan) {
                    int k = r.next(4);
                    if (k == 0) {
                        world.chars[co].temp = CT_LGUARD;
                    } else if (k == 1) {
                        world.chars[co].flags |= CF_USURP;
                    } else if (k == 2) {
                        world.chars[co].flags |= CF_PLAYER;
                    }
                }
                if (r.next(8) == 0) {
                    world.chars[co].used = USE_NONACTIVE;
                }
            }
            char buf[300];
            snprintf(buf, sizeof(buf), "%s", r.next(2) ? "Hear me, all of you!" : "x");
            Character(cn).shout(r.next(10) ? buf : nullptr);
            d.add(round);
            l_dorun.fold(d);
            l_litan.fold(d);
            l_npc.fold(d);
            l_far.fold(d);
            s.fold_people(d);
        }

        /* who ignores whom, with and without the flag */
        for (int round = 0; round < 300; round++) {
            s.restore();
            for (int n = 28; n < 61; n++) {
                {
                    const int value = r.next(6) ? r.range(0, 2000) : dorun;
                    set_old_slot(world.chars[litan], 'a', n, value);
                }
            }
            d.add(Character(dorun).ignored_by(Character(litan), 0));
            d.add(Character(dorun).ignored_by(Character(litan), 1));
            d.add(Character(dorun).ignored_by(Character(litan), r.range(-1, 2)));
        }
    });
    CHECK(d.h == 3548446628843568308ULL);
}

TEST_CASE("characterize: away, group, spell ignoring and numbers or names as arguments")
{
    Digest d;
    in_scene(d, 73, [&](Scene &s) {
        Listener l_dorun(MAXPLAYER - 1);
        l_dorun.attach(dorun);
        Rng r(0xaf);

        const char *const msgs[] = {"brb", nullptr, "",
                                    "a message far longer than forty-eight characters, cut off there", "%s %d"};
        for (int round = 0; round < 40; round++) {
            const char *m = msgs[r.next(ARRAYSIZE(msgs))];
            char buf[100];
            if (m) {
                snprintf(buf, sizeof(buf), "%s", m);
            }
            Character(dorun).toggle_afk(m ? buf : nullptr);
            l_dorun.fold(d);
            fold_char(d, dorun);
        }

        for (int round = 0; round < 7; round++) {
            Character(r.next(2) ? dorun : litan).toggle_spellignore();
            l_dorun.fold(d);
            d.add(world.chars[dorun].flags & CF_SPELLIGNORE);
            d.add(world.chars[litan].flags & CF_SPELLIGNORE);
        }

        for (int round = 0; round < 400; round++) {
            for (int n = 0; n < 12; n++) {
                {
                    const int value = r.next(3) ? r.range(0, 30) : 0;
                    set_old_slot(world.chars[dorun], 'a', n, value);
                }
            }
            int co = r.range(-1, 30);
            d.add(Character(dorun).has_in_group(Character(co)));
        }

        const char *const args[] = {nullptr, "",    "0",    "1",    "1352",  "17x",    "-5",       "Tomtane",
                                    "litan", "lit", "self", "SELF", "Dorun", "nobody", "Tomtane ", "99999"};
        for (const char *a : args) {
            d.add(dbatoi(a));
            d.add(Character(dorun).char_from_arg(a));
            d.add(Character(s.npc).char_from_arg(a));
        }
    });
    CHECK(d.h == 5739736004596632751ULL); /* "99999" is past the characters: nobody (0) */
}

TEST_CASE("characterize: NPC sayings with sounds")
{
    Digest d;
    in_scene(d, 74, [&](Scene &s) {
        Listener l_dorun(MAXPLAYER - 1), l_litan(MAXPLAYER - 2);
        l_dorun.attach(dorun);
        l_litan.attach(litan);

        const char *const lines[] = {
                "#12#Hello", "#5Hi", "##x", "#0#zero", "#abc", "plain",  "#3##double", "#300#loud#",
                "#",         "#7",   "",    "# space", "#12",  "x#12#y", "#-4#",       "#99999999999#z"};
        for (int cn : {dorun, s.npc, s.other_npc}) {
            for (const char *t : lines) {
                s.restore();
                Character(cn).speak("%s", t);
                Character(cn).speak("%s and %d", t, 42);
                l_dorun.fold(d);
                l_litan.fold(d);
                s.fold_people(d);
            }
        }
    });
    CHECK(d.h == 8416177252078549573ULL);
}

TEST_CASE("characterize: when someone was last seen")
{
    Digest d;
    in_scene(d, 75, [&](Scene &s) {
        Listener l_dorun(MAXPLAYER - 1);
        l_dorun.attach(dorun);
        Rng r(0x5ee);

        /* local time in UTC, whatever the machine's zone */
        const char *tz = getenv("TZ");
        std::string old_tz = tz ? tz : "";
        setenv("TZ", "UTC", 1);
        tzset();

        const unsigned long long askers[] = {0, CF_IMP, CF_GOD, CF_USURP, CF_STAFF, CF_IMP | CF_GOD};
        for (int round = 0; round < 500; round++) {
            s.restore();
            world.chars[dorun].flags |= askers[r.next(ARRAYSIZE(askers))];
            for (int i = 0; i < r.next(40); i++) {
                game().clock.advance();
            }
            time_t now = merc_time();
            const int ago[] = {0,         3600, 24 * 3600 - 1, 24 * 3600, 2 * 24 * 3600, 3 * 24 * 3600, 40 * 24 * 3600,
                               -24 * 3600};
            int target = litan;
            world.chars[target].login_date = (int)(now - ago[r.next(ARRAYSIZE(ago))]);
            world.chars[target].logout_date = (int)(now - ago[r.next(ARRAYSIZE(ago))]);
            if (r.next(4) == 0) {
                world.chars[target].flags |= CF_GOD;
            }
            if (r.next(3) == 0) {
                world.chars[target].flags |= CF_INVISIBLE;
            }
            world.chars[target].used = r.next(2) ? USE_ACTIVE : USE_NONACTIVE;
            char name[60];
            switch (r.next(7)) {
            case 0:
                snprintf(name, sizeof(name), "%s", "");
                break;
            case 1:
                snprintf(name, sizeof(name), "%d", target);
                break;
            case 2:
                snprintf(name, sizeof(name), "%d", s.npc);
                break;
            case 3:
                snprintf(name, sizeof(name), "%s", world.chars[s.npc].name);
                break;
            case 4:
                snprintf(name, sizeof(name), "%s", "nobody at all");
                break;
            case 5:
                snprintf(name, sizeof(name), "%s", "self");
                break;
            default:
                snprintf(name, sizeof(name), "%s", world.chars[target].name);
                break;
            }
            Character(dorun).tell_last_seen(name);
            d.add(round);
            l_dorun.fold(d);
        }
        if (tz) {
            setenv("TZ", old_tz.c_str(), 1);
        } else {
            unsetenv("TZ");
        }
        tzset();
    });
    CHECK(d.h == 13354883521443658616ULL);
}
