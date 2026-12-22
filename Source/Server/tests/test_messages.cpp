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
 * Who is told what (game/session/messages.cpp): a line to one character,
 * talk, emotes, happenings and sounds around a place, the talk of the staff
 * and the imps, announcements that respect who wants to be unseen, and an
 * NPC's call for help.
 */
#include "testutil.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "core/numbers.h"
#include "app/game.h"
#include "net/connection.h"

#include "fixture.h"

namespace {

constexpr int X = ARENA_X, Y = ARENA_Y;

/* characters with a connection each, from the last slot down */
struct Crowd {
    BlankWorld w;
    std::vector<std::unique_ptr<Listener>> ears;
    std::vector<Character> who;

    Character adds(Character c)
    {
        ears.push_back(std::make_unique<Listener>(MAXPLAYER - 1 - (int)ears.size()));
        ears.back()->attach(c.nr());
        who.push_back(c);
        return c;
    }
    Character player(int x, int y, unsigned long long flags = 0, const char *name = "Player")
    {
        return adds(make_player({.name = name, .flags = flags, .x = x, .y = y}));
    }
    /* what the nth was told since the last call */
    std::string heard(size_t n)
    {
        return all_told(*ears[n]);
    }
    /* which of them were told something, "1" each */
    std::string hearers()
    {
        std::string s;
        for (size_t n = 0; n < ears.size(); n++) {
            s += heard(n).empty() ? '0' : '1';
        }
        return s;
    }
};

} // namespace

/* ---- one character ---- */

TEST_CASE("telling one character: a long line goes in pieces of 120 characters that the client joins")
{
    Crowd t;
    Character c = t.player(X, Y);

    for (size_t len : {1u, 119u, 120u, 121u, 240u, 241u}) {
        INFO("length ", len);
        std::string text;
        for (size_t n = 0; n < len; n++) {
            text += (char)('a' + n % 26);
        }
        c.log(3, "%s", text.c_str());
        std::string joined;
        size_t pieces = 0;
        for (const merc_Envelope &e : messages(*t.ears[0])) {
            REQUIRE(e.which_body == merc_Envelope_log_tag);
            CHECK(e.body.log.font == 3);
            pieces++;
            joined += e.body.log.text;
            CHECK(e.body.log.more == (pieces * 120 < len));
        }
        CHECK(joined == text);
        CHECK(pieces == (len + 119) / 120);
    }
    c.log(1, "%s", "");
    CHECK(messages(*t.ears[0]).empty());
}

TEST_CASE(
        "telling one character: nobody without a connection; a connection that is somebody else's by now is forgotten")
{
    Crowd t;
    Character c = t.player(X, Y), other = make_player({.name = "Other", .x = X + 2, .y = Y});

    other.log(1, "hello\n");
    CHECK(t.heard(0).empty());
    other->connection = c->connection; /* the client plays c now */
    other.log(1, "hello\n");
    CHECK(t.heard(0).empty());
    CHECK(other->connection == 0);
    for (int nr : {MAXPLAYER, -1}) {
        other->connection = nr;
        other.log(1, "hello\n");
        CHECK(other->connection == nr);
    }
}

/* ---- around a place ---- */

namespace {

/* one in the middle, then one at the edge and one just past it on each side */
void surround(Crowd &t, int reach)
{
    t.player(X, Y);
    for (int far : {reach, reach + 1}) {
        t.player(X - far, Y);
        t.player(X + far, Y);
        t.player(X, Y - far);
        t.player(X, Y + far);
    }
}

} // namespace

TEST_CASE("around a place: happenings, emotes and talk reach twelve tiles each way, sounds eight")
{
    {
        Crowd t;
        surround(t, 12);
        game().map.area_log(Character(), Character(), X, Y, 2, "%s %d\n", "bang", 7);
        CHECK(t.heard(0) == "bang 7\n");
        CHECK(t.hearers() == "011110000");
        game().map.area_emote(t.who[0], X, Y, 2, "He laughs.\n");
        CHECK(t.hearers() == "111110000");
        game().map.area_say(t.who[0], X, Y, "hello");
        CHECK(t.hearers() == "111110000");
    }
    Crowd t;
    surround(t, 8);
    game().map.area_sound(Character(), Character(), X, Y, 5);
    std::string sounds;
    for (auto &ear : t.ears) {
        sounds += messages(*ear).empty() ? '0' : '1';
    }
    CHECK(sounds == "111110000");
}

TEST_CASE("around a place: at the map's corners too")
{
    for (auto [x, y] : {std::pair{1, 1}, {MAPX - 2, MAPY - 2}}) {
        INFO("at ", x, ",", y);
        Crowd t;
        t.player(x, y);
        game().map.area_log(Character(), Character(), x, y, 2, "bang\n");
        CHECK(t.hearers() == "1");
        game().map.area_emote(t.who[0], x, y, 2, "He laughs.\n");
        CHECK(t.hearers() == "1");
        game().map.area_say(t.who[0], x, y, "hello");
        CHECK(t.hearers() == "1");
        game().map.area_sound(Character(), Character(), x, y, 5);
        CHECK(messages(*t.ears[0]).size() == 1);
    }
}

TEST_CASE("around a place: the two left out hear nothing")
{
    Crowd t;
    Character a = t.player(X, Y), b = t.player(X + 1, Y);

    t.player(X + 2, Y);
    game().map.area_log(a, b, X, Y, 2, "bang\n");
    CHECK(t.hearers() == "001");
    game().map.area_log(b, Character(), X, Y, 2, "bang\n");
    CHECK(t.hearers() == "101");
    game().map.area_sound(a, b, X, Y, 5);
    std::string sounds;
    for (auto &ear : t.ears) {
        sounds += messages(*ear).empty() ? '0' : '1';
    }
    CHECK(sounds == "001");
}

TEST_CASE("around a place: what is noticed reaches as far as one can see, but not the two left out nor the stunned")
{
    BlankWorld w;
    std::vector<Character> all = {make_player({.x = X, .y = Y})};
    auto who_noticed = [&](Character skip1, Character skip2) {
        std::string s;
        game().map.area_notify(skip1, skip2, X, Y, NT_GOTHIT, 77, 0, 0, 0);
        for (Character c : all) {
            s += c->attack_cn == 77 ? '1' : '0'; /* what being hit does */
            c->attack_cn = 0;
        }
        return s;
    };

    for (int far : {12, 13}) {
        for (auto [dx, dy] : {std::pair{-far, 0}, {far, 0}, {0, -far}, {0, far}}) {
            all.push_back(make_player({.x = X + dx, .y = Y + dy}));
        }
    }
    CHECK(who_noticed(Character(), Character()) == "111110000");
    CHECK(who_noticed(all[0], all[2]) == "010110000");
    all[1]->stunned = 1;
    CHECK(who_noticed(Character(), Character()) == "101110000");
}

TEST_CASE("around a place: a sound is fainter the further away, and comes from its side")
{
    Crowd t;
    const struct {
        int dx, dy, pan;
    } rows[] = {{0, 0, 0}, {3, 0, -500}, {-3, 0, 500}, {0, 4, -500}, {0, -4, 500}, {2, -2, 0}, {8, 8, -500}};

    for (const auto &r : rows) {
        t.player(X + r.dx, Y + r.dy);
    }
    game().map.area_sound(Character(), Character(), X, Y, 5);
    for (size_t n = 0; n < std::size(rows); n++) {
        INFO("from ", rows[n].dx, ",", rows[n].dy);
        const std::vector<merc_Envelope> all = messages(*t.ears[n]);
        REQUIRE(all.size() == 1);
        CHECK(all[0].body.play_sound.sample == 5);
        const int away = rows[n].dx * rows[n].dx + rows[n].dy * rows[n].dy;
        CHECK(all[0].body.play_sound.volume == std::max(-150 - 30 * away, -5000));
        CHECK(all[0].body.play_sound.pan == rows[n].pan);
    }
}

TEST_CASE("talk: everybody around hears who speaks; one who is unseen is somebody to those below him")
{
    Crowd t;
    Character god = t.player(X, Y, CF_GOD, "Zeus");

    t.player(X + 1, Y);
    t.player(X + 2, Y, CF_GOD);
    game().map.area_say(god, X, Y, "hello");
    for (size_t n = 0; n < 3; n++) {
        CHECK(t.heard(n) == "Zeus: \"hello\"\n");
    }
    god->flags |= CF_INVISIBLE;
    game().map.area_say(god, X, Y, "hello");
    CHECK(t.heard(0) == "Zeus: \"hello\"\n");
    CHECK(t.heard(1) == "Somebody says: \"hello\"\n");
    CHECK(t.heard(2) == "Zeus: \"hello\"\n");
}

TEST_CASE("talk: NPCs within six tiles who see the speaker answer, not when he is unseen")
{
    Crowd t;
    Character ann = t.player(X, Y, 0, "Ann");
    std::vector<Character> npcs;

    for (int dx : {-6, 6, -7, 7}) {
        Character npc = make_npc({.name = "Bob", .skill = 100, .x = X + dx, .y = Y});
        npc->npc.talkative = 1;
        npcs.push_back(npc);
    }
    game().map.area_say(ann, X, Y, "bye");
    std::string heard = t.heard(0);
    CHECK(heard == "Ann: \"bye\"\nBob: \"Goodbye, Ann.\"\nBob: \"Goodbye, Ann.\"\n");

    ann->flags |= CF_INVISIBLE;
    game().map.area_say(ann, X, Y, "bye");
    CHECK(t.heard(0) == "Ann: \"bye\"\n");
    ann->flags &= ~(unsigned long long)CF_INVISIBLE;
    for (Character npc : npcs) {
        npc->skill[SK_PERCEPT][ST_TOTAL] = 0;
        npc->flags |= CF_BODY;
    }
    game().map.area_say(ann, X, Y, "bye");
    CHECK(t.heard(0) == "Ann: \"bye\"\n");
}

TEST_CASE("talk and emotes: not heard by who ignores the speaker altogether, unless it is a god")
{
    Crowd t;
    Character ann = t.player(X, Y, 0, "Ann"), bob = t.player(X + 1, Y, 0, "Bob");

    bob->player.hard_ignored[HARD_IGNORED - 1] = ann.nr();
    game().map.area_say(ann, X, Y, "hello");
    CHECK(t.hearers() == "10");
    game().map.area_emote(ann, X, Y, 2, "Ann laughs.\n");
    CHECK(t.hearers() == "10");
    game().map.area_say(bob, X, Y, "hello");
    CHECK(t.hearers() == "11");
    ann->flags |= CF_GOD;
    game().map.area_say(ann, X, Y, "hello");
    CHECK(t.hearers() == "11");
    game().map.area_emote(ann, X, Y, 2, "Ann laughs.\n");
    CHECK(t.hearers() == "11");

    ann->flags &= ~(unsigned long long)CF_GOD;
    bob->player.hard_ignored[HARD_IGNORED - 1] = 0;
    bob->player.ignored[0] = ann.nr(); /* ignored only when far away */
    game().map.area_say(ann, X, Y, "hello");
    CHECK(t.hearers() == "11");
    game().map.area_emote(ann, X, Y, 2, "Ann laughs.\n");
    CHECK(t.hearers() == "11");
}

/* ---- groups ---- */

namespace {

/* one of each: a plain player, staff, an imp, a usurped monster, a god, staff who turned the talk off, and an imp
   without a connection */
struct OneOfEach : Crowd {
    OneOfEach()
    {
        player(X, Y);
        player(X + 2, Y, CF_STAFF);
        player(X + 4, Y, CF_IMP);
        adds(make_npc({.name = "Rat", .flags = CF_USURP, .x = X + 6, .y = Y}));
        player(X + 8, Y, CF_GOD);
        player(X + 10, Y, CF_STAFF | CF_NOSTAFF);
        make_player({.name = "Away", .flags = CF_IMP, .x = X + 12, .y = Y});
    }
};

} // namespace

TEST_CASE("groups: the staff's talk reaches staff, imps and usurped monsters who want it, the imps' talk only the "
          "last two")
{
    OneOfEach t;

    game().announcer.staff(2, "%s\n", "news");
    CHECK(t.heard(1) == "news\n");
    CHECK(t.hearers() == "001100");
    game().announcer.staff(2, "%s\n", "news");
    CHECK(t.hearers() == "011100");
    game().announcer.imps(2, "%s\n", "news");
    CHECK(t.heard(2) == "news\n");
    CHECK(t.hearers() == "000100");
}

TEST_CASE("groups: what admins are told of somebody who wants to be unseen reaches only those as high as he")
{
    OneOfEach t;
    Character plain = t.who[0], staff = t.who[1], imp = t.who[2];

    game().announcer.admins(plain, "%s\n", "news");
    CHECK(t.heard(1) == "news\n");
    CHECK(t.hearers() == "001101");
    for (unsigned long long flag : {(unsigned long long)CF_INVISIBLE, (unsigned long long)CF_NOWHO}) {
        INFO("flag ", flag);
        imp->flags |= flag;
        game().announcer.admins(imp, "news\n");
        CHECK(t.hearers() == "001100");
        imp->flags &= ~flag;
        staff->flags |= flag;
        game().announcer.admins(staff, "news\n");
        CHECK(t.hearers() == "011101");
        staff->flags &= ~flag;
    }
}

TEST_CASE("announcements: every player hears them; those as high as the one they are about are told who speaks")
{
    OneOfEach t;
    Character plain = t.who[0], imp = t.who[2];

    game().announcer.announce(plain, imp, "%s came.\n", "Ann");
    for (size_t n = 0; n < t.who.size(); n++) {
        CHECK(t.heard(n) == "[Player] Ann came.\n");
    }
    game().announcer.announce(imp, imp, "Ann came.\n");
    CHECK(t.heard(0) == "Ann came.\n"); /* below him: not who */
    CHECK(t.heard(1) == "Ann came.\n");
    CHECK(t.heard(2) == "[Player] Ann came.\n");
    CHECK(t.heard(4) == "[Player] Ann came.\n");
    t.hearers();
    imp->flags |= CF_INVISIBLE;
    game().announcer.announce(imp, imp, "Ann came.\n");
    CHECK(t.hearers() == "001110");
    game().announcer.announce(Character(), imp, "Ann came.\n");
    CHECK(t.heard(4) == "Ann came.\n"); /* about nobody: said by nobody */
    t.hearers();
    game().announcer.announce(plain, Character(), "Ann came.\n");
    CHECK(t.heard(0) == "Ann came.\n");
    t.hearers();
    game().announcer.announce(plain, imp, "%s", "");
    CHECK(t.hearers() == "111111");
    const std::string nothing;
    game().announcer.announce(plain, imp, nothing.c_str(), 0);
    game().announcer.caution(plain, imp, nothing.c_str(), 0);
    CHECK(t.hearers() == "000000");
}

TEST_CASE("announcements: an announcement and a caution differ in colour")
{
    Crowd t;
    Character c = t.player(X, Y);

    game().announcer.announce(c, Character(), "%s\n", "news");
    game().announcer.caution(c, Character(), "%s\n", "news");
    const std::vector<merc_Envelope> all = messages(*t.ears[0]);
    REQUIRE(all.size() == 2);
    CHECK(all[0].body.log.font == 2);
    CHECK(all[1].body.log.font == 0);
    CHECK(std::string(all[1].body.log.text) == "news\n");
}

/* ---- calls for help ---- */

namespace {

/* an NPC that comes when this number is called */
Character helper(int code, int x, int y)
{
    Character c = make_npc({.name = "Guard", .x = x, .y = y});

    c->npc.help_code = code;
    return c;
}

bool called(Character c)
{
    return c->npc_state.shout_pos != 0;
}

} // namespace

TEST_CASE("calling for help: every NPC that listens to this call hears it, wherever it is, but no player and no body")
{
    BlankWorld w;
    Character caller = helper(5, X, Y);
    Character near = helper(5, X + 2, Y), far = helper(5, X + 400, Y), other = helper(6, X + 4, Y);
    Character body = helper(5, X + 6, Y), away = helper(5, X + 8, Y), played = helper(5, X + 10, Y);

    body->flags |= CF_BODY;
    away->used = USE_NONACTIVE;
    played->flags |= CF_USURP;
    caller->npc.shout_code = 5;
    caller.as_npc().call_for_help();
    CHECK(called(near));
    CHECK(near->npc_state.shout_pos == XY2M(X, Y));
    CHECK(called(far));
    CHECK_FALSE(called(other));
    CHECK_FALSE(called(body));
    CHECK_FALSE(called(away));
    CHECK_FALSE(called(played));
    CHECK_FALSE(called(caller));
}

TEST_CASE("calling for help: call number three is heard only by the three nearest")
{
    const int orders[][5] = {{1, 2, 3, 4, 5}, {5, 4, 3, 2, 1}, {3, 1, 5, 2, 4}, {2, 5, 1, 4, 3}, {4, 3, 5, 1, 2}};

    for (const auto &order : orders) {
        INFO("first is number ", order[0]);
        BlankWorld w;
        Character caller = helper(3, X, Y);
        std::vector<Character> all;

        caller->npc.shout_code = 3;
        for (int away : order) {
            all.push_back(helper(3, X + (away % 2 ? 4 * away : 0), Y + (away % 2 ? 0 : -4 * away)));
        }
        helper(4, X + 1, Y);
        Character body = helper(3, X, Y + 1), away = helper(3, X, Y + 2), played = helper(3, X, Y + 3);
        body->flags |= CF_BODY;
        away->used = USE_NONACTIVE;
        played->flags |= CF_USURP;
        caller.as_npc().call_for_help();
        for (size_t n = 0; n < all.size(); n++) {
            INFO("number ", order[n]);
            CHECK(called(all[n]) == (order[n] <= 3));
        }
        CHECK_FALSE(called(body));
        CHECK_FALSE(called(away));
        CHECK_FALSE(called(played));
    }
}

TEST_CASE("being hit: who is not fighting turns on the attacker, unless he does not want to or is giving something")
{
    BlankWorld w;
    Character c = make_player({});
    const struct {
        const char *name;
        int type, attacks, peaceful, order, stunned, then;
    } rows[] = {{"hit", NT_GOTHIT, 0, 0, 0, 0, 77},
                {"missed", NT_GOTMISS, 0, 0, 0, 0, 77},
                {"fighting already", NT_GOTHIT, 5, 0, 0, 0, 5},
                {"does not fight back", NT_GOTHIT, 0, 1, 0, 0, 0},
                {"giving", NT_GOTHIT, 0, 0, DR_GIVE, 0, 0},
                {"stunned", NT_GOTHIT, 0, 0, 0, 1, 0},
                {"only sees", NT_SEE, 0, 0, 0, 0, 0}};

    for (const auto &r : rows) {
        INFO("row: ", r.name);
        c->attack_cn = (unsigned short)r.attacks;
        c->player.dont_fight_back = r.peaceful;
        c->misc_action = (unsigned)r.order;
        c->stunned = r.stunned;
        c.notify(r.type, 77, 0, 0, 0);
        CHECK(c->attack_cn == r.then);
    }
}
