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
 * The Stats window: what it lists and what raising costs (game/stat_sheet.h),
 * what a click on it does (stats.cpp) and what it shows (stats_view.cpp).
 */
#include "doctest.h"
#include "interface_doubles.h"
#include "null_platform.h"

#include "platform/keys.h"
#include "game/mouse.h"
#include "game/panel_draw.h"

namespace {

constexpr int SWORD = 3, LOCK_PICKING = 7, BARTERING = 12, LIGHT = 14;
static_assert(skill_table[LIGHT].sortkey == 'R' && skill_table[SWORD].sortkey == 'C' &&
              skill_table[BARTERING].sortkey == 'G');

struct KeyPlatform : NullPlatform {
    int held = 0; /* one VK_ code */
    int key_down(int vk) override
    {
        return vk == held;
    }
};

/* a character with 1000 points who knows Sword, Bartering and the spell Light, his Stats window clicked by row */
struct StatScene {
    WithRenderer rr;
    WithSocket net;
    WithSound sound;
    KeyPlatform keys;
    Platform *old = app().platform;
    cplayer &pl = client().world.pl;
    StatSheet &stats = client().stats;

    StatScene()
    {
        app().platform = &keys;
        client().chat = Chat{};
        client().input = InputState{};
        client().screen = ScreenState{};
        pl = cplayer{};
        stats = StatSheet{};
        for (int stat = 0; stat < STATS; stat++) {
            know(stat, stat < STAT_SKILL ? 10 : 0);
        }
        for (int skill : {SWORD, BARTERING, LIGHT}) {
            know(STAT_SKILL + skill, 10);
        }
        pl.points = 1000;
        modern();
        fit();
    }
    ~StatScene()
    {
        app().platform = old;
    }
    int *parts(int stat)
    {
        return stat < STAT_HP      ? pl.attrib[stat]
               : stat == STAT_HP   ? pl.hp
               : stat == STAT_END  ? pl.end
               : stat == STAT_MANA ? pl.mana
                                   : pl.skill[stat - STAT_SKILL];
    }
    void know(int stat, int value, int most = 100, int hard = 2)
    {
        int *p = parts(stat);

        p[ST_BARE] = value;
        p[ST_TOTAL] = value + 5;
        p[ST_MAX] = most;
        p[ST_DIFFICULTY] = hard;
    }
    void fit()
    {
        int spells;
        stats.sort();
        const int learned = stats.learned(&spells);
        ui_fit_skills(learned, spells);
    }
    enum Part {
        NAME = 50,
        PLUS = 138,
        MINUS = 152
    };
    /* a click on a row's name, + or - */
    int click(int row, Part part, int state = MS_LB_UP)
    {
        const ui_rect &p = client().layout.panels[UI_STATS];
        const int x = part == NAME ? part : part + client().layout.stat_base;

        return mouse_stats(p.x + x, p.y + ui_row_top(row) + 5, state);
    }
    int update(int state = MS_LB_UP)
    {
        const ui_rect &p = client().layout.panels[UI_STATS];

        return mouse_stats(p.x + 130, p.y + ui_row_top(8 + client().layout.skill_rows) + 6, state);
    }
    /* the Stat commands sent since the last call: "stat x times" each */
    std::string sent()
    {
        std::string all;

        for (const auto &b : net.raw) {
            merc_Envelope e;
            REQUIRE(envelope_decode(b.data() + ENVELOPE_HEADER, b.size() - ENVELOPE_HEADER, e));
            if (e.which_body == merc_Envelope_stat_tag) {
                all += std::to_string(e.body.stat.which) + " x " + std::to_string(e.body.stat.times) + "\n";
            }
        }
        net.raw.clear();
        return all;
    }
    /* what a row shows, its pieces from left to right */
    std::string shown(int row)
    {
        const int y = client().layout.panels[UI_STATS].y + ui_row_top(row) + 2;
        std::string all;

        rr.texts.clear();
        rr.glyphs.clear();
        stats_panel.draw();
        for (const std::string &t : rr.texts) {
            const size_t comma = t.find(',');
            if (std::stoi(t.substr(comma + 1)) == y) {
                all += t.substr(t.find(' ') + 1) + "|";
            }
        }
        for (const std::string &g : rr.glyphs) { /* the + and - */
            if (std::stoi(g.substr(g.find(',') + 1)) == y) {
                all += g.back();
            }
        }
        return all;
    }
};

} // namespace

TEST_CASE("stats: the list has the learned skills first, spells last among them, each group by name")
{
    StatScene s;
    int spells;

    CHECK(s.stats.learned(&spells) == 3);
    CHECK(spells == 1);
    CHECK(s.stats.skill(0).nr == SWORD);
    CHECK(s.stats.skill(1).nr == BARTERING);
    CHECK(s.stats.skill(2).nr == LIGHT);
    s.know(STAT_SKILL + LOCK_PICKING, 1); /* learned now: after Bartering, both are of the group G */
    s.stats.sort();
    CHECK(s.stats.skill(1).nr == BARTERING);
    CHECK(s.stats.skill(2).nr == LOCK_PICKING);
    CHECK(s.stats.learned(&spells) == 4);
}

TEST_CASE("stats: each kind of stat has its own cost, and none past the race's maximum")
{
    StatScene s; /* value 10, difficulty 2 */

    CHECK(s.stats.cost(AT_WILL) == 10 * 10 * 10 * 2 / 20);
    CHECK(s.stats.cost(STAT_HP) == 10 * 2);
    CHECK(s.stats.cost(STAT_END) == 10 * 2 / 2);
    CHECK(s.stats.cost(STAT_MANA) == 10 * 2);
    CHECK(s.stats.cost(STAT_SKILL + SWORD) == 10 * 10 * 10 * 2 / 40);
    for (int stat : {(int)AT_WILL, STAT_HP, STAT_END, STAT_MANA, STAT_SKILL + SWORD}) {
        s.know(stat, 100);
        CHECK(s.stats.cost(stat) == StatSheet::NEVER);
        s.stats.raise(stat);
        CHECK(s.stats.raised(stat) == 0);
    }
    CHECK(s.stats.points_left() == 1000);
}

TEST_CASE("stats: a click on + puts a point in as long as it can be paid, - takes it back with what it cost")
{
    StatScene s;

    s.pl.points = 45; /* hitpoints from 10: 20, then 22, then 24 */
    CHECK(s.click(STAT_HP, StatScene::PLUS) == 1);
    CHECK(s.stats.points_left() == 25);
    s.click(STAT_HP, StatScene::PLUS);
    s.click(STAT_HP, StatScene::PLUS); /* 3 left: too little */
    CHECK(s.stats.raised(STAT_HP) == 2);
    CHECK(s.stats.points_left() == 3);
    CHECK(s.stats.bare(STAT_HP) == 12);
    CHECK(s.stats.total(STAT_HP) == 17);
    s.click(STAT_HP, StatScene::MINUS);
    CHECK(s.stats.points_left() == 25);
    s.click(STAT_HP, StatScene::MINUS);
    s.click(STAT_HP, StatScene::MINUS); /* nothing left to take back */
    CHECK(s.stats.raised(STAT_HP) == 0);
    CHECK(s.stats.points_left() == 45);
    CHECK(s.sent() == ""); /* nothing goes out before Update */
}

TEST_CASE("stats: Shift puts ten points in at once and Ctrl ninety")
{
    StatScene s;

    s.pl.points = 1000000;
    s.keys.held = VK_SHIFT;
    s.click(STAT_END, StatScene::PLUS);
    CHECK(s.stats.raised(STAT_END) == 10);
    s.keys.held = VK_CONTROL;
    s.click(STAT_MANA, StatScene::PLUS);
    CHECK(s.stats.raised(STAT_MANA) == 90);
    s.click(STAT_MANA, StatScene::MINUS);
    CHECK(s.stats.raised(STAT_MANA) == 0);
}

TEST_CASE("stats: Update sends every stat's points once, the skills in the list's order")
{
    StatScene s;

    s.click(AT_AGIL, StatScene::PLUS);
    s.click(8 + 1, StatScene::PLUS); /* Bartering */
    s.click(8 + 0, StatScene::PLUS); /* Sword */
    s.click(8 + 0, StatScene::PLUS);
    CHECK(s.update() == 1);
    CHECK(s.sent() == std::to_string(AT_AGIL) + " x 1\n" + std::to_string(STAT_SKILL + SWORD) + " x 2\n" +
                              std::to_string(STAT_SKILL + BARTERING) + " x 1\n");
    CHECK(s.stats.points_left() == 1000);
    s.update();
    CHECK(s.sent() == "");
}

TEST_CASE("stats: points stay with their skill when one is learned before Update")
{
    StatScene s;

    s.click(8 + 1, StatScene::PLUS);
    REQUIRE(s.stats.raised(STAT_SKILL + BARTERING) == 1);
    s.know(STAT_SKILL + 0, 1); /* Hand to Hand comes before Sword: every row moves down by one */
    s.fit();
    REQUIRE(s.stats.skill(2).nr == BARTERING);
    s.update();
    CHECK(s.sent() == std::to_string(STAT_SKILL + BARTERING) + " x 1\n");
}

TEST_CASE("stats: the rows of a scrolled list are the skills they show")
{
    StatScene s;

    client().layout.skill_cap = 1;
    s.fit();
    scroll_skills(2);
    REQUIRE(client().screen.skill_pos == 2);
    s.click(8, StatScene::PLUS);
    CHECK(s.stats.raised(STAT_SKILL + LIGHT) == 1);
    CHECK(s.stats.raised(STAT_SKILL + SWORD) == 0);
}

TEST_CASE("stats: a skill's name uses it on the selected character, a right click explains and remembers it")
{
    StatScene s;
    merc_Envelope e;

    client().input.selected_char = 77;
    CHECK(s.click(8 + 2, StatScene::NAME) == 1);
    REQUIRE(s.net.raw.size() == 1);
    REQUIRE(envelope_decode(s.net.raw[0].data() + ENVELOPE_HEADER, s.net.raw[0].size() - ENVELOPE_HEADER, e));
    REQUIRE(e.which_body == merc_Envelope_skill_tag);
    CHECK(e.body.skill.skill == (unsigned)LIGHT);
    CHECK(e.body.skill.cn == 77);
    s.click(8 + 0, StatScene::NAME, MS_RB_UP);
    CHECK(client().input.last_skill == SWORD);
    CHECK(std::string(client().chat.logtext[0]) == skill_table[SWORD].desc);
    CHECK(s.click(AT_WILL, StatScene::NAME) == 0); /* an attribute is not used */
}

TEST_CASE("stats: a right click says what + , - and Update do")
{
    StatScene s;

    s.click(AT_WILL, StatScene::PLUS, MS_RB_UP);
    CHECK(std::string(client().chat.logtext[0]) == "Raise Willpower.");
    s.click(STAT_MANA, StatScene::MINUS, MS_RB_UP);
    CHECK(std::string(client().chat.logtext[0]) == "Lower Mana.");
    s.click(8 + 0, StatScene::PLUS, MS_RB_UP);
    CHECK(std::string(client().chat.logtext[0]) == "Raise Sword.");
    s.update(MS_RB_UP);
    CHECK(std::string(client().chat.logtext[0]) == "Make the changes permanent");
    CHECK(s.stats.points_left() == 1000);
}

TEST_CASE("stats: a row shows its name, base value, modified value, the next cost, and + and - where they do something")
{
    StatScene s;

    CHECK(s.shown(AT_WILL) == "Willpower          10| 15|    100|+");
    CHECK(s.shown(STAT_HP) == "Hitpoints          10| 15|     20|+");
    CHECK(s.shown(8 + 1) == "Bartering          10| 15|     50|+");
    s.stats.raise(STAT_HP);
    CHECK(s.shown(STAT_HP) == "Hitpoints          11| 16|     22|+-");
    s.pl.points = 41; /* 21 left: one short of the next hitpoint */
    CHECK(s.shown(STAT_HP) == "Hitpoints          11| 16|     22|-");
    s.know(STAT_HP, 100);
    CHECK(s.shown(STAT_HP) == "Hitpoints         101|106|-");
}
