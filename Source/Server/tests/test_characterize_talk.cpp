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
 * Characterisation test for NPC chat (game/npc/conversation.cpp, was talk.cpp
 * npc_hear and its answers):
 * a player says each row of the keyword table to NPCs that know it, in
 * many spellings (only the essential words, extra words, fill words,
 * synonyms, upper case, ! and ?, the NPC's name), and some made-up
 * sentences; the rows with a special answer are said again under varied
 * conditions (master, kindred, enemy, talkative or not, merchant, health,
 * stronghold points and experience, attack targets, spells on the NPC,
 * greetings, the stop keyword, the time of day). What the player is told,
 * the NPC's, the player's and a bystander's records and the log lines are
 * folded into a digest. Each sentence starts from the same records.
 * Recorded on the code before the chat moved into a class; see
 * test_characterize.cpp for the idea.
 */
#include "testutil.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/app.h"
#include "game/npc/conversation.h"

#include "characterize.h"

namespace {

const int dorun = 1, litan = 1352;

std::vector<Conversation::Row> the_rows(void)
{
    std::vector<Conversation::Row> rows;
    Conversation::Row row;
    for (int n = 0; Conversation::row(n, row); n++) {
        rows.push_back(row);
    }
    return rows;
}

void lift(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (m >= 0 && m < MAPX * MAPY && world.map[m].ch == (unsigned)cn) {
        world.map[m].ch = 0;
    }
}

bool knows(int cn, const Conversation::Row &row)
{
    const struct character &c = world.chars[cn];
    return c.npc.knowledge >= row.value && (c.npc.know_area == row.area || c.npc.know_area == 12345 || row.area == 0) &&
           (!row.temp || row.temp == (int)c.temp);
}

/* left word of the synonym table for a right word, if there is one */
const char *synonym_for(const std::string &w)
{
    static const char *const pairs[][2] = {{"what", "whats"},    {"where", "wheres"},  {"danger", "enemies"},
                                           {"thief", "thieves"}, {"hello", "hail"},    {"bye", "goodbye"},
                                           {"who", "whos"},      {"quest", "mission"}, {"exit", "leave"},
                                           {"one", "1"},         {"ruby", "rubies"},   {"place", "point"}};
    for (auto &p : pairs) {
        if (w == p[0]) {
            return p[1];
        }
    }
    return nullptr;
}

struct Words {
    std::vector<std::string> all, essential;
    bool question = false, exclam = false, name = false;
};

Words words_of(const Conversation::Row &row)
{
    Words w;
    for (int m = 0; row.words[m]; m++) {
        const char *k = row.words[m];
        if (k[1] == 0) {
            if (k[0] == '?') {
                w.question = true;
            } else if (k[0] == '!') {
                w.exclam = true;
            } else if (k[0] == '$') {
                w.name = true;
            }
            continue;
        }
        w.all.push_back(k + 1);
        if (k[0] == '!') {
            w.essential.push_back(k + 1);
        }
    }
    return w;
}

std::string join(const std::vector<std::string> &v)
{
    std::string s;
    for (auto &x : v) {
        if (!s.empty()) {
            s += ' ';
        }
        s += x;
    }
    return s;
}

/* the spellings of one row said to an NPC called <name> */
std::vector<std::string> sentences(const Conversation::Row &row, const std::string &name, Rng &r)
{
    Words w = words_of(row);
    std::string marks = std::string(w.question ? "?" : "") + (w.exclam ? "!" : "");
    std::string named = w.name ? name + " " : "";
    std::vector<std::string> out;
    out.push_back(named + join(w.all) + marks);
    out.push_back(named + join(w.essential) + marks);
    out.push_back(join(w.all));
    out.push_back(name + ", " + join(w.all) + " banana" + marks);
    {
        std::string s = "Oh, " + named;
        for (auto &x : w.all) {
            const char *syn = synonym_for(x);
            std::string t = syn ? syn : x;
            if (!t.empty()) {
                t[0] = toupper(t[0]);
            }
            s += "the " + t + " - ";
        }
        out.push_back(s + "?!" + marks);
    }
    {
        std::vector<std::string> some;
        for (auto &x : w.all) {
            if (r.next(3)) {
                some.push_back(x);
            }
        }
        if (r.next(2)) {
            some.push_back(w.all.empty() ? "what" : w.all[r.next((int)w.all.size())]);
        }
        out.push_back(join(some) + (r.next(2) ? "?" : "") + (r.next(3) ? "" : "!") + (r.next(3) ? "" : " " + name));
    }
    return out;
}

struct Saved {
    int cn;
    struct character c;
    unsigned int tile;
    int m;
};

Saved save(int cn)
{
    int m = world.chars[cn].x + world.chars[cn].y * MAPX;
    return {cn, world.chars[cn], world.map[m].ch, m};
}

void restore(const Saved &s)
{
    lift(s.cn);
    world.chars[s.cn] = s.c;
    world.map[s.m].ch = s.tile;
}

struct Chat {
    Digest &d;
    Listener &ls;

    /* say one sentence to npc; every record back as it was afterwards */
    void say(int npc, const std::string &text)
    {
        Saved a = save(npc), b = save(dorun), c = save(litan);
        char buf[300];
        snprintf(buf, sizeof(buf), "%s", text.c_str());
        Character(npc).as_npc().hear(Character(dorun), buf);
        d.add((long long)text.size());
        for (char ch : text) {
            d.add(ch);
        }
        for (int cn : {npc, dorun, litan}) {
            struct character rec = world.chars[cn];
            for (int n = 0; n < 40; n++) {
                unsigned int in = rec.item[n];
                if (in && in < MAXITEM) {
                    d.add(world.items[in].temp);
                }
            }
            fold_bytes(d, &rec, sizeof(rec));
        }
        ls.fold(d);
        for (int n = 1; n < MAXEFFECT; n++) {
            if (world.effects[n].used) {
                d.add(n);
                fold_bytes(d, &world.effects[n], sizeof(struct effect));
                world.effects[n].used = 0;
            }
        }
        restore(a);
        restore(b);
        restore(c);
    }
};

/* the world for one case: Dorun next to the NPCs, light everywhere they stand */
void setup(int seed)
{
    srandom(seed);
    game().item_pool.init();
    game().pathfinder.init();
    ensure_see_map();
    for (int n = 0; n < MAXEFFECT; n++) {
        world.effects[n].used = 0;
    }
    world.chars[dorun].flags &= ~(CF_GOD | CF_IMP | CF_CREATOR | CF_STAFF | CF_SHUTUP | CF_INVISIBLE);
}

void stand_by(int speaker, int npc, int off)
{
    lift(speaker);
    stand(speaker, world.chars[npc].x + off, world.chars[npc].y);
}

/* every row to the NPCs that know it, in its spellings */
unsigned long long every_row(void)
{
    OpenWorld w;
    setup(71);
    Digest d;
    Rng r(0x7a1c);
    std::vector<Conversation::Row> rows = the_rows();
    REQUIRE(rows.size() > 200);
    std::vector<int> npcs = chars_where(is_npc, 2000);
    REQUIRE(npcs.size() > 100);
    int probe = npcs[40];

    LogTo log("talk.log");
    capture_stderr([&] {
        Listener ls(MAXPLAYER - 1);
        ls.attach(dorun);
        Chat chat{d, ls};
        for (size_t n = 0; n < rows.size(); n++) {
            const Conversation::Row &row = rows[n];
            std::vector<int> who;
            for (int cn : npcs) {
                if (knows(cn, row) && who.size() < 2) {
                    who.push_back(cn);
                }
            }
            std::vector<int> knowing;
            for (int cn : npcs) {
                if (knows(cn, row)) {
                    knowing.push_back(cn);
                }
            }
            if (knowing.size() > 2) {
                who.push_back(knowing[2 + r.next((int)knowing.size() - 2)]);
            }
            bool made_up = who.empty();
            Saved p = save(probe);
            if (made_up) { /* nobody in the world knows it: the probe learns it */
                world.chars[probe].npc.knowledge = row.value;
                world.chars[probe].npc.know_area = row.area;
                if (row.temp) {
                    world.chars[probe].temp = row.temp;
                }
                who.push_back(probe);
            }
            d.add((long long)n);
            d.add((long long)who.size());
            for (size_t k = 0; k < who.size(); k++) {
                int npc = who[k];
                stand_by(dorun, npc, 1);
                world.map[world.chars[npc].x + world.chars[npc].y * MAPX].light = 200;
                std::vector<std::string> said = sentences(row, world.chars[npc].name, r);
                for (size_t s = 0; s < said.size(); s++) {
                    if (k == 0 || s < 2) {
                        chat.say(npc, said[s]);
                    }
                }
            }
            if (made_up) {
                restore(p);
            }
        }
        /* made-up sentences: nothing known, names, marks only, long, odd characters */
        int npc = npcs[10];
        stand_by(dorun, npc, 1);
        std::string name = world.chars[npc].name;
        for (const std::string &s :
             {std::string(""), std::string("?"), std::string("!!!"), name, name + "?", "hello " + name + "!",
              std::string("the a an of"), std::string("banana split"), std::string("WHERE IS THE TAVERN?"),
              std::string("where-is the  tavern ?"), std::string("tavern where"),
              std::string("one two three four five six seven eight nine ten eleven twelve thirteen fourteen "
                          "fifteen sixteen seventeen eighteen nineteen twenty twentyone twentytwo"),
              std::string("averyveryveryveryveryveryveryverylongwordindeedmorethanforty letters?"),
              std::string("wh@t is th%s %d?"), std::string("  hello   ") + name + "  "}) {
            chat.say(npc, s);
        }
        for (int k = 0; k < 120; k++) {
            const Conversation::Row &a = rows[r.next((int)rows.size())], &b = rows[r.next((int)rows.size())];
            Words wa = words_of(a), wb = words_of(b);
            std::vector<std::string> mix = wa.all;
            for (auto &x : wb.all) {
                if (r.next(2)) {
                    mix.push_back(x);
                }
            }
            int to = npcs[r.next((int)npcs.size())];
            stand_by(dorun, to, 1);
            chat.say(to,
                     join(mix) + (r.next(2) ? "?" : "") + (r.next(4) ? "" : " " + std::string(world.chars[to].name)));
        }
    });
    fold_log(d, log.file);
    return d.h;
}

/* the rows with a special answer, under varied conditions */
unsigned long long special_rows(void)
{
    OpenWorld w;
    setup(73);
    Digest d;
    Rng r(0x5bec);
    std::vector<Conversation::Row> rows = the_rows();
    std::vector<int> npcs = chars_where(is_npc, 2000);
    REQUIRE(npcs.size() > 100);

    /* one NPC of each kind the special rows name, plus some others */
    std::vector<int> kinds;
    for (int cn : npcs) {
        int t = world.chars[cn].temp;
        if (t == CT_CANDLEGUARD || t == CT_PRIEST || (world.chars[cn].flags & CF_MERCHANT)) {
            if (kinds.size() < 12) {
                kinds.push_back(cn);
            }
        }
    }
    for (int k = 0; k < 6; k++) {
        kinds.push_back(npcs[20 + 37 * k]);
    }
    int companion = npcs[55];
    int victim = npcs[200];
    kinds.push_back(companion);
    int body = 0;
    for (int cn = 1; cn < MAXCHARS && !body; cn++) {
        if (world.chars[cn].used == USE_ACTIVE && (world.chars[cn].flags & CF_BODY)) {
            body = cn;
        }
    }
    /* spells for #spellinfo-like answers */
    std::vector<int> spells;
    for (int in = 1; in < MAXITEM && spells.size() < 3; in++) {
        if (world.items[in].used == USE_EMPTY) {
            world.items[in].used = USE_ACTIVE;
            snprintf(world.items[in].name, sizeof(world.items[in].name), "Spell%d", (int)spells.size());
            world.items[in].active = 18 * 60 * 3 + 18 * 7 + 5 + 400 * (int)spells.size();
            spells.push_back(in);
        }
    }

    const char *targets[] = {"Tomtane",         "litan",  "Dorun",   "",     "Nobody",
                             "Tomtane Tomtane", "Litanx", "Tomtane", "LITAN"};
    const int points[] = {0, 1, 5, 6, 8, 9, 99, 100, 101, 400, -3};
    const int totals[] = {0, 45122, 45123, 45123 * 2 + 1, 45123 * 125, 45123 * 126, 45123 * 500};

    LogTo log("talk.log");
    capture_stderr([&] {
        Listener ls(MAXPLAYER - 1);
        ls.attach(dorun);
        Chat chat{d, ls};
        for (size_t n = 0; n < rows.size(); n++) {
            const Conversation::Row &row = rows[n];
            if (!row.special) {
                continue;
            }
            Words wd = words_of(row);
            for (int round = 0; round < 512; round++) {
                int npc = round < 8 ? companion : kinds[r.next((int)kinds.size())];
                Saved sn = save(npc), sd = save(dorun), sl = save(litan);
                struct character &c = world.chars[npc];
                struct character &p = world.chars[dorun];
                stand_by(dorun, npc, 1);
                {
                    static const int offs[] = {2, 2, 2, 39, 40, 41, 45};
                    int off = offs[r.next(7)];
                    lift(litan);
                    stand_on(litan, world.chars[npc].x + (world.chars[npc].x < MAPX / 2 ? off : -off) +
                                            world.chars[npc].y * MAPX);
                }
                Saved sv = save(victim);
                stand_by(victim, npc, -2);
                world.map[c.x + c.y * MAPX].light = 200;

                c.npc.knowledge = row.value - (r.next(6) == 0);
                c.npc.know_area = r.next(6) ? row.area : 12345;
                if (row.temp && r.next(8)) {
                    c.temp = row.temp;
                }
                switch (r.next(4)) {
                case 0:
                    c.npc_state.master = dorun;
                    break;
                case 1:
                    c.npc.special_sub = p.kindred | (r.next(2) ? 0 : KIN_PURPLE);
                    c.npc_state.exp_earned = r.next(3) ? 1 : 2;
                    break;
                default:
                    c.npc_state.master = r.next(2) ? 0 : litan;
                    break;
                }
                if (r.next(5) == 0) {
                    {
                        const int value = dorun | (r.next(2) << 16);
                        c.npc_state.enemies[r.next(12)] = value;
                    }
                }
                if (r.next(3) == 0) {
                    c.npc_state.enemies[0] = r.next(2) ? dorun : 7;
                }
                c.any.awake = r.next(3) == 0 ? dorun : 1 + r.next(1000);
                {
                    static const int talk[] = {0, 0, 10, 10, 10, -25, -1, -2, -20, -21};
                    c.npc.talkative = talk[r.next(10)];
                }
                c.flags = r.next(2) ? (c.flags | CF_MERCHANT) : (c.flags & ~CF_MERCHANT);
                {
                    static const int fr[] = {600, 551, 550, 549, 300, 251, 250, 249, 100};
                    c.hp[ST_TOTAL] = 50 + r.next(200);
                    c.a_hp = c.hp[ST_TOTAL] * fr[r.next(9)] + (r.next(2) ? 0 : 1);
                }
                for (int k = 0; k < 20; k++) {
                    c.spell[k] = 0;
                }
                for (int k = 0; k < (int)spells.size(); k++) {
                    if (r.next(2)) {
                        c.spell[r.next(2) ? 0 : r.next(20)] = spells[k];
                    }
                }
                if (r.next(3) == 0) {
                    snprintf(c.npc.say_greeting, sizeof(c.npc.say_greeting), "%s",
                             r.next(2) ? "#5Hello, %s, welcome!" : "Hi %s.");
                } else if (r.next(2)) {
                    c.npc.say_greeting[0] = r.next(2) ? 0 : '#';
                }
                if (r.next(4) == 0) {
                    c.temp = CT_PRIEST;
                }
                p.kindred = r.next(2) ? (p.kindred | KIN_PURPLE) : (p.kindred & ~KIN_PURPLE);
                {
                    int pts = points[r.next(11)];
                    p.player.bskills_below = r.next(3) ? 0 : 25 * r.next(4) + r.next(25);
                    p.player.bskills_at = r.next(2) ? pts : 0;
                    p.player.bskills_above = r.next(4) == 0 ? r.next(60) : 0;
                    p.player.candles_returned = r.next(5) == 0 ? r.next(5) : 0;
                    p.player.bs_points = r.next(3) ? 0 : r.next(40);
                    if (r.next(3) == 0) { /* exactly pts */
                        p.player.bskills_below = p.player.bskills_above = p.player.candles_returned = 0;
                        p.player.bs_points = 0;
                        p.player.bskills_at = pts;
                    }
                    p.points_tot = totals[r.next(7)] + r.next(2);
                    p.points = r.next(1000);
                }
                world.globals->mdday = 1 + r.next(6);
                world.globals->mdyear = 3 + r.next(4);
                world.globals->mdtime = r.next(2) ? 3600 * r.next(24) + r.next(60) : r.next(24 * 3600);
                if (r.next(3) == 0) {
                    snprintf(c.npc.stop_keyword, sizeof(c.npc.stop_keyword), "%s", "halt");
                    snprintf(c.npc.stop_reply, sizeof(c.npc.stop_reply), "%s", r.next(2) ? "Halting, %s." : "");
                }

                std::string text;
                std::string first = wd.all.empty() ? "attack" : wd.all[0];
                switch (r.next(6)) {
                case 0:
                    switch (r.next(4)) {
                    case 0:
                        text = join(wd.all) + " " + world.chars[victim].name;
                        break;
                    case 1:
                        text = join(wd.all) + " " + (r.next(2) ? "x" : std::string(50, 'q'));
                        break;
                    default:
                        text = join(wd.all) + " " + targets[r.next(9)];
                        break;
                    }
                    break;
                case 1:
                    text = first + " " + c.name;
                    break;
                case 2:
                    text = first + "  " + (body ? world.chars[body].name : "x");
                    break;
                case 3:
                    text = r.next(2) ? "halt" : "HALT";
                    break;
                default:
                    text = join(wd.all) + (wd.question ? "?" : "") + (wd.exclam ? "!" : "");
                    break;
                }
                if (wd.name || r.next(4) == 0) {
                    text = std::string(c.name) + " " + text;
                }
                d.add(round);
                chat.say(npc, text);
                restore(sv);
                restore(sl);
                restore(sd);
                restore(sn);
            }
        }
        /* attack orders at the edge of the companion's reach (distance 40), at a spot well inside the map */
        {
            Saved sn = save(companion), sd = save(dorun), sl = save(litan);
            struct character &c = world.chars[companion];
            c.temp = CT_COMPANION;
            c.npc_state.master = dorun;
            c.npc.talkative = 10;
            c.npc.knowledge = 100;
            int m0 = 0;
            for (int m = 300 + 300 * MAPX; m < 700 * MAPX && !m0; m += 7) {
                bool ok = true;
                for (int k = -1; k <= 42 && ok; k++) {
                    ok = free_tile(m + k);
                }
                if (ok) {
                    m0 = m;
                }
            }
            REQUIRE(m0);
            lift(companion);
            stand_on(companion, m0);
            stand_on(dorun, m0 - 1);
            for (int off : {39, 40, 41}) {
                lift(litan);
                stand_on(litan, m0 + off);
                REQUIRE(v(world.chars[litan].x) == (m0 + off) % MAPX);
                d.add(off);
                chat.say(companion, "attack Tomtane");
            }
            restore(sl);
            restore(sd);
            restore(sn);
        }
    });
    fold_log(d, log.file);
    return d.h;
}

} // namespace

TEST_CASE("characterize: NPC chat, every row of the keyword table")
{
    unsigned long long got = every_row();
    CHECK(got == 11146011695074456967ULL);
}

TEST_CASE("characterize: NPC chat, the special answers")
{
    unsigned long long got = special_rows();
    CHECK(got == 5161903335099424431ULL);
}

/* rows whose keywords once had a stray or missing marker (",?want", "sorceress", "powerful"):
   the word now counts as written */
TEST_CASE("NPC chat: the amulet, sorceress, powerful and bronze armor rows need or welcome their word")
{
    OpenWorld w;
    setup(79);
    std::vector<int> npcs = chars_where(is_npc, 2000);
    int npc = npcs[40];
    LogTo log("talk.log");
    std::string answers;
    auto ask = [&](int temp, int area, int knowledge, const char *text) {
        Saved s = save(npc);
        world.chars[npc].temp = temp;
        world.chars[npc].npc.know_area = area;
        world.chars[npc].npc.knowledge = knowledge;
        world.chars[npc].npc.talkative = 10;
        stand_by(dorun, npc, 1);
        char buf[200];
        snprintf(buf, sizeof(buf), "%s", text);
        Character(npc).as_npc().hear(Character(dorun), buf);
        restore(s);
        std::string text_now = read_file(log.file);
        std::string line = text_now.substr(answers.size());
        answers = text_now;
        return line;
    };
    capture_stderr([&] {
        const int under = 13, maze = 11, thief = 1; /* AR_UNDER_I, AR_MMAZE, AR_THIEF */
        CHECK(ask(246, under, 100, "how powerful?").find("\"Very.\"") != std::string::npos);
        CHECK(ask(246, under, 100, "how do i get there?").find("\"Very.\"") == std::string::npos);
        CHECK(ask(108, maze, 50, "tell me about the sorceress?").find("called Jane") != std::string::npos);
        CHECK(ask(108, maze, 50, "tell me a story?").find("called Jane") == std::string::npos);
        CHECK(ask(25, thief, 25, "why do you want the amulet?").find("stole my amulet") != std::string::npos);
        /* a missing comma made "!armor" "?" one required keyword, "!armor?",
           which no sentence has (the question mark is a word of its own) */
        const int joe = 7; /* AR_JOE; the row is template 64's */
        CHECK(ask(64, joe, 25, "why do you want the bronze armor?").find("a gift from my father") != std::string::npos);
    });
}

TEST_CASE("NPC chat: a dead NPC (its corpse during the death mist) hears nothing")
{
    /* the corpse lies on its tile for the death mist's first 9 ticks; talk nearby reached
       its conversation and it could answer */
    OpenWorld w;
    setup(79);
    std::vector<int> npcs = chars_where(is_npc, 2000);
    int npc = npcs[40];
    LogTo log("talk.log");
    capture_stderr([&] {
        world.chars[npc].temp = 246;
        world.chars[npc].npc.know_area = 13; /* AR_UNDER_I */
        world.chars[npc].npc.knowledge = 100;
        world.chars[npc].npc.talkative = 10;
        stand_by(dorun, npc, 1);
        for (int yy = -3; yy <= 3; yy++) {
            for (int xx = -3; xx <= 3; xx++) {
                world.map[(world.chars[npc].x + xx) + (world.chars[npc].y + yy) * MAPX].light = 200;
            }
        }
        char buf[64];
        snprintf(buf, sizeof(buf), "how powerful?");
        game().map.area_say(Character(dorun), world.chars[dorun].x, world.chars[dorun].y, buf);
        std::string alive = read_file(log.file);
        CHECK(alive.find("\"Very.\"") != std::string::npos); /* alive: it answers */

        world.chars[npc].flags |= CF_BODY;
        game().map.area_say(Character(dorun), world.chars[dorun].x, world.chars[dorun].y, buf);
        CHECK(read_file(log.file) == alive);
    });
}
