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
 * What the public web API answers (web/web_api.cpp), each page on a small world: who is listed and who is not, in
 * which order, and every field.
 */
#include "testutil.h"

#include <string>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "game/effects/effect_kind.h"
#include "fixture.h"
#include "web/json.h"
#include "web/web_api.h"

namespace {

std::string page(const std::string &what, const ApiParams &params = {})
{
    const ApiReply r = web_api(what, params);

    CHECK(r.status == 200);
    return r.json;
}

/* the names a list page shows, in its order */
std::string names(const std::string &what, const ApiParams &params = {})
{
    const std::string json = page(what, params), key = "\"name\":\"";
    std::string out;

    for (size_t at = json.find(key); at != std::string::npos; at = json.find(key, at + 1)) {
        const size_t from = at + key.size();

        out += (out.empty() ? "" : " ") + json.substr(from, json.find('"', from) - from);
    }
    return out;
}

/* a player who has been online for so many minutes and is away now */
Character away(const char *name, int points, int minutes_online = 0, unsigned long long flags = 0)
{
    static int n;
    Character c = make_player({.name = name, .flags = flags, .x = ARENA_X + ++n % 20, .y = ARENA_Y + 5 + n / 20 % 20});

    c->points_tot = points;
    c->total_online_time = minutes(minutes_online);
    c->used = USE_NONACTIVE;
    return c;
}

} // namespace

TEST_CASE("JSON: fields in their order, numbers, text with what must be escaped, lists")
{
    CHECK(JsonObject().str() == "{}");
    CHECK(JsonObject().integer("a", -5).real("b", 2.5).yes("c", true).yes("d", false).null("e").str() ==
          R"({"a":-5,"b":2.5000,"c":true,"d":false,"e":null})");
    CHECK(JsonObject().real("a", 0.0 / 0.0).str() == R"({"a":0.0000})");
    CHECK(JsonObject().text("t", "say \"hi\"\\\n\xe4").str() == "{\"t\":\"say \\\"hi\\\"\\\\\\u000a\\u00e4\"}");
    CHECK(JsonObject().numbers("n", {1, 2}).numbers("none", {}).str() == R"({"n":[1,2],"none":[]})");
    CHECK(JsonObject().objects("o", {JsonObject().integer("x", 1).str(), "{}"}).str() == R"({"o":[{"x":1},{}]})");
}

TEST_CASE("web API: status tells the world's numbers, the date and the moon")
{
    BlankWorld w;
    struct global &g = *game().world.globals.data();

    g.character_cnt = MAXCHARS / 4;
    g.awake = MAXCHARS / 8;
    g.item_cnt = MAXITEM / 2;
    g.effect_cnt = MAXEFFECT;
    g.recv = g.send = 1LL << 29;
    g.load = 7;
    g.load_avg = 250;
    g.uptime = 100 * TICKS;
    g.total_online_time = 250 * TICKS;
    g.players_online = 3;
    g.queuesize = -5;
    g.mdday = 14;
    g.mdyear = 9;
    g.mdtime = 13 * 3600 + 5 * 60;
    const std::string all = page("status");

    for (const char *part :
         {"\"characters_percent\":25.0000", "\"awake_percent\":50.0000", "\"items_percent\":50.0000",
          "\"effects_percent\":100.0000", "\"traffic_gb\":1.0000", "\"cpu_current\":7", "\"cpu_average\":2.5000",
          "\"uptime_seconds\":100", "\"players_online\":3", "\"players_average\":2.5000", "\"waiting\":0",
          "\"free_slots\":5", "\"day\":14", "\"year\":9", "\"time\":\"13:05\"", "\"moon\":\"full\"", "\"up\":true"}) {
        INFO(part, " in ", all);
        CHECK(has(all, part));
    }
    g.queuesize = 4; /* more want in than there is room for */
    CHECK(has(page("status"), "\"waiting\":4,\"free_slots\":0"));
    for (auto [day, moon] : {std::pair{0, "new"}, {1, "growing"}, {13, "growing"}, {15, "dwindling"}, {28, "new"}}) {
        INFO("day ", day);
        g.mdday = day;
        CHECK(has(page("status"), std::string("\"moon\":\"") + moon + "\""));
    }
    g = {};
    CHECK(has(page("status"), "\"awake_percent\":0.0000"));
    CHECK(has(page("status"), "\"players_average\":0.0000"));
}

TEST_CASE("web API: an entry of a list has the number, name, race and rank, and whether one sees him play")
{
    BlankWorld w;
    const struct {
        unsigned kindred;
        const char *race;
    } rows[] = {{KIN_MERCENARY, "Mercenary"}, {KIN_TEMPLAR, "Templar"},         {KIN_HARAKIM, "Harakim"},
                {KIN_SEYAN_DU, "Seyan'Du"},   {KIN_ARCHTEMPLAR, "Archtemplar"}, {KIN_ARCHHARAKIM, "Archharakim"},
                {KIN_SORCERER, "Sorcerer"},   {KIN_WARRIOR, "Warrior"},         {KIN_MALE, "Monster"}};
    Character c = make_player({.name = "Ann"});

    for (const auto &r : rows) {
        c->kindred = (int)r.kindred;
        CHECK(page("who") == "{\"players\":[{\"cn\":" + std::to_string(c.nr()) + ",\"name\":\"Ann\",\"race\":\"" +
                                     r.race + "\",\"rank\":\"Private\",\"active\":true}]}");
    }
    c->points_tot = 1 << 30;
    CHECK_FALSE(has(page("who"), "Private"));
    c->used = USE_NONACTIVE;
    CHECK(has(page("top"), "\"active\":false"));
    c->used = USE_ACTIVE;
    c->flags |= CF_NOWHO; /* he plays, but nobody is told */
    CHECK(has(page("top"), "\"active\":false"));
}

TEST_CASE("web API: who plays, the gods and the staff: not who hides, nor an NPC")
{
    BlankWorld w;

    CHECK(page("who") == R"({"players":[]})");
    make_player({.name = "Ann"});
    make_player({.name = "Ghost", .flags = CF_INVISIBLE, .x = ARENA_X + 1});
    make_player({.name = "Nolist", .flags = CF_NOLIST, .x = ARENA_X + 2});
    make_player({.name = "Nowho", .flags = CF_NOWHO, .x = ARENA_X + 3});
    make_npc({.name = "Rat", .x = ARENA_X + 4});
    make_npc({.name = "Stone", .flags = CF_GOD | CF_STAFF, .x = ARENA_X + 5});
    away("Away", 10);
    make_player({.name = "Zeus", .flags = CF_GOD | CF_STAFF, .x = ARENA_X + 6});
    make_player({.name = "Hades", .flags = CF_GOD | CF_NOLIST, .x = ARENA_X + 7});
    away("Hera", 0, 0, CF_GOD);
    make_player({.name = "Bill", .flags = CF_STAFF, .x = ARENA_X + 8});
    CHECK(names("who") == "Ann Zeus Bill");
    CHECK(names("gods") == "Zeus Hera");
    CHECK(names("staff") == "Bill");
}

TEST_CASE("web API: fifty at most play")
{
    BlankWorld w;

    for (int n = 0; n < 55; n++) {
        make_player({.name = "One", .x = ARENA_X + n % 10, .y = ARENA_Y + n / 10});
    }
    CHECK(names("who").size() == 50 * 4 - 1);
}

TEST_CASE("web API: the rankings: the best first, equals in the order of their numbers, one rank alone if asked")
{
    BlankWorld w;
    Character ann = away("Ann", 1000, 9), bob = away("Bob", 5000, 99), cid = away("Cid", 1000, 0);

    away("Zeus", 9000, 0, CF_GOD);
    away("Nolist", 9000, 0, CF_NOLIST);
    make_npc({.name = "Rat", .x = ARENA_X + 9}); /* no player */
    ann->player.deaths = 2;
    ann->player.times_saved = 1;
    bob->player.deaths = 1;
    CHECK(names("top") == "Bob Ann Cid");
    CHECK(names("xtop") == "Cid Ann Bob"); /* 1001 / 1, 1001 / 10, 5001 / 100 a minute */
    CHECK(has(page("xtop"), "\"ppm\":1001"));
    CHECK(has(page("xtop"), "\"ppm\":50}"));
    CHECK(names("dtop") == "Cid Bob Ann"); /* the fewest */
    CHECK(has(page("dtop"), "\"deaths_saves\":3"));
    const int rank = Ranks::rank_of(5000);
    REQUIRE(rank != Ranks::rank_of(1000));
    CHECK(names("xtop", {{"rank", std::to_string(rank)}}) == "Bob");
    CHECK(names("dtop", {{"rank", std::to_string(rank)}}) == "Bob");
    CHECK(names("xtop", {{"rank", "0"}}) == "Cid Ann Bob");
    CHECK(cid->used == USE_NONACTIVE);
}

TEST_CASE("web API: a ranking has twenty-five places, and a better one drives out the last")
{
    BlankWorld w;

    for (int n = 1; n <= 26; n++) {
        away(n == 1 ? "Worst" : n == 26 ? "Best" : "Some", n);
    }
    const std::string all = names("top");

    CHECK(all.rfind("Best ", 0) == 0);
    CHECK_FALSE(has(all, "Worst"));
    CHECK(all.size() == 4 + 24 * 5);
}

TEST_CASE("web API: a player's page")
{
    BlankWorld w;
    Character c = make_player({.name = "Ann", .kindred = KIN_MERCENARY});
    const std::string path = "char/" + std::to_string(c.nr());

    copy_text(c->description, "Ann is new.");
    c->player.deaths = 3;
    c->player.times_saved = 2;
    c->player.gorge_solved = 4;
    CHECK(page(path) == "{\"cn\":" + std::to_string(c.nr()) +
                                ",\"name\":\"Ann\",\"rank\":\"Private\",\"description\":\"Ann is new.\",\"gender\":"
                                "\"she\",\"god\":false,\"deaths\":3,\"saves\":2,\"labyrinth\":4,\"bravery\":"
                                "\"cautious\",\"wealth\":null}");
    c->kindred |= KIN_MALE | KIN_PURPLE;
    c->player.player_kills = 6;
    CHECK(has(page(path), "\"gender\":\"he\""));
    CHECK(has(page(path), "\"purple_kills\":6"));

    /* gold in the hand's purse and the bank, in silver */
    for (auto [gold, words] : {std::pair{1000, "null"},
                               {1001, "\"fairly rich\""},
                               {10001, "\"rich\""},
                               {100001, "\"very rich\""},
                               {1000001, "\"extremely rich\""}}) {
        INFO("gold ", gold);
        c->gold = gold * 100 - 50;
        c->player.bank = 50;
        CHECK(has(page(path), std::string("\"wealth\":") + words));
    }
    const struct {
        int above, at, below;
        const char *words;
    } kills[] = {{5, 2, 2, "very brave"}, {4, 2, 2, "brave"}, {2, 2, 3, "brave"}, {2, 2, 4, "cautious"}};
    for (const auto &k : kills) {
        INFO("kills ", k.above, " ", k.at, " ", k.below);
        c->player.kills_above = k.above;
        c->player.kills_at = k.at;
        c->player.kills_below = k.below;
        CHECK(has(page(path), std::string("\"bravery\":\"") + k.words + "\""));
    }
    c->flags |= CF_GOD; /* nothing more is told of a god */
    CHECK(has(page(path), "\"god\":true}"));
}

TEST_CASE("web API: who is no player has no page, and there is no page of another name")
{
    BlankWorld w;
    Character rat = make_npc({.name = "Rat"});

    for (const std::string &what : {"char/" + std::to_string(rat.nr()), std::string("char/0"), std::string("char/-1"),
                                    "char/" + std::to_string(MAXCHARS), std::string("char/x")}) {
        INFO(what);
        const ApiReply r = web_api(what, {});

        CHECK(r.status == 404);
        CHECK(r.json == R"({"error":"no such player"})");
    }
    for (const char *what : {"", "hog", "whole", "/who"}) {
        INFO(what);
        CHECK(web_api(what, {}).status == 404);
        CHECK(web_api(what, {}).json == R"({"error":"no such API"})");
    }
}

TEST_CASE("web API: the effects under way")
{
    BlankWorld w;

    CHECK(page("effects") == R"({"effects":[]})");
    const int fx = fx_add_effect(FX_TELEPORTMIST, 12, 34, 56, 0).nr();
    CHECK(page("effects") == "{\"effects\":[{\"nr\":" + std::to_string(fx) + ",\"type\":" +
                                     std::to_string(FX_TELEPORTMIST) + ",\"duration\":12,\"data\":[34,56,0]}]}");
}
