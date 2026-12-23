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
 * The public JSON API (web_api.h), ported from info.c.
 */
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "web/json.h"
#include "web/web_api.h"
#include "core/server.h"
#include "core/helper.h"

namespace {

const int MAX_LISTED = 50, TOP = 25;

/* a record's text field, which may fill its array to the end */
template <size_t N> std::string field(const char (&s)[N])
{
    return std::string(s, strnlen(s, N));
}

const char *racename(int kin)
{
    static const struct {
        int kin;
        const char *name;
    } races[] = {{KIN_MERCENARY, "Mercenary"}, {KIN_TEMPLAR, "Templar"},         {KIN_HARAKIM, "Harakim"},
                 {KIN_SEYAN_DU, "Seyan'Du"},   {KIN_ARCHTEMPLAR, "Archtemplar"}, {KIN_ARCHHARAKIM, "Archharakim"},
                 {KIN_SORCERER, "Sorcerer"},   {KIN_WARRIOR, "Warrior"}};

    for (const auto &r : races) {
        if (kin & r.kin) {
            return r.name;
        }
    }
    return "Monster";
}

/* "active" as the lists show it: online and not hidden */
bool shown_active(int cn)
{
    return Character(cn)->used == USE_ACTIVE && !Character(cn).has(CF_INVISIBLE | CF_NOWHO);
}

/* one entry of a player list */
JsonObject entry(int cn, bool active)
{
    const struct character &c = Character(cn).rec();
    JsonObject o;

    o.integer("cn", cn).text("name", field(c.name)).text("race", racename(c.kindred));
    o.text("rank", rank_name[Ranks::rank_of(c.points_tot)]).yes("active", active);
    return o;
}

ApiReply list(const char *key, const std::vector<std::string> &entries)
{
    return {200, JsonObject().objects(key, entries).str()};
}

bool listed_player(int n)
{
    const struct character &c = Character(n).rec();

    return c.used != USE_EMPTY && (c.flags & CF_PLAYER);
}

/* cn with his value among the best TOP: before the first that is worse (lower_wins: higher); equals keep their order */
void insert_top(std::vector<std::pair<long long, int>> &top, long long value, int cn, bool lower_wins)
{
    size_t at = 0;

    while (at < top.size() && (lower_wins ? value >= top[at].first : value <= top[at].first)) {
        at++;
    }
    top.insert(top.begin() + (long)at, {value, cn});
    if (top.size() > (size_t)TOP) {
        top.pop_back();
    }
}

ApiReply status(const ApiParams &)
{
    const struct global &g = *game().world.globals.data();
    const int day = g.mdday % 28 + 1;
    char clock[16];
    JsonObject o;

    snprintf(clock, sizeof(clock), "%d:%02d", g.mdtime / 3600, (g.mdtime / 60) % 60);
    o.integer("characters", g.character_cnt).real("characters_percent", 100.0 / MAXCHARS * g.character_cnt);
    o.integer("awake", g.awake).real("awake_percent", g.character_cnt ? 100.0 / g.character_cnt * g.awake : 0);
    o.integer("items", g.item_cnt).real("items_percent", 100.0 / MAXITEM * g.item_cnt);
    o.integer("effects", g.effect_cnt).real("effects_percent", 100.0 / MAXEFFECT * g.effect_cnt);
    o.real("traffic_gb", (g.recv + g.send) / (1024.0 * 1024 * 1024));
    o.integer("cpu_current", g.load).real("cpu_average", g.load_avg / 100.0);
    o.integer("uptime_seconds", g.uptime / TICKS).integer("players_online", g.players_online);
    o.real("players_average", g.uptime ? (double)g.total_online_time / (double)g.uptime : 0);
    o.integer("waiting", g.queuesize > 0 ? g.queuesize : 0).integer("free_slots", g.queuesize > 0 ? 0 : -g.queuesize);
    o.integer("day", g.mdday).integer("year", g.mdyear).text("time", clock);
    o.text("moon", day == 1 ? "new" : day < 15 ? "growing" : day == 15 ? "full" : "dwindling").yes("up", true);
    return {200, o.str()};
}

/* the first MAX_LISTED players that belong on the list */
template <class Belongs> ApiReply players_who(Belongs belongs)
{
    std::vector<std::string> e;

    for (int n = 1; n < MAXCHARS && (int)e.size() < MAX_LISTED; n++) {
        if (listed_player(n) && belongs(Character(n))) {
            e.push_back(entry(n, shown_active(n)).str());
        }
    }
    return list("players", e);
}

ApiReply who(const ApiParams &)
{
    return players_who(
            [](Character c) { return c->used == USE_ACTIVE && !c.has(CF_INVISIBLE | CF_NOLIST | CF_NOWHO); });
}

ApiReply gods(const ApiParams &)
{
    return players_who([](Character c) { return c.is_god() && !c.has(CF_NOLIST); });
}

ApiReply staff(const ApiParams &)
{
    return players_who([](Character c) { return !c.is_god() && c.is_staff(); });
}

/* the players top/xtop/dtop consider */
bool rankable(int n, int srank)
{
    const struct character &c = Character(n).rec();

    return listed_player(n) && !(c.flags & (CF_GOD | CF_NOLIST)) && (!srank || Ranks::rank_of(c.points_tot) == srank);
}

/* a ranking of the rankable players by value, the best first */
struct Ranking {
    /* what a player is ranked by */
    long long (*value)(const struct character &c);
    /* the lower value is the better one */
    bool lower_wins = false;
    /* the JSON field each entry shows the value in; nullptr: no field */
    const char *shown_as = nullptr;
    /* srank: only that rank, 0: all */
    ApiReply reply(int srank) const;
};

ApiReply Ranking::reply(int srank) const
{
    std::vector<std::pair<long long, int>> best;
    std::vector<std::string> e;

    for (int n = 1; n < MAXCHARS; n++) {
        if (rankable(n, srank)) {
            insert_top(best, value(Character(n).rec()), n, lower_wins);
        }
    }
    for (const auto &[v, cn] : best) {
        JsonObject o = entry(cn, shown_active(cn));

        if (shown_as) {
            o.integer(shown_as, v);
        }
        e.push_back(o.str());
    }
    return list("players", e);
}

int rank_asked(const ApiParams &p)
{
    const auto it = p.find("rank");

    return it == p.end() ? 0 : atoi(it->second.c_str());
}

/* by experience */
ApiReply top(const ApiParams &)
{
    static const Ranking points{.value = [](const struct character &c) -> long long { return c.points_tot; }};

    return points.reply(0);
}

/* by experience per minute online */
ApiReply xtop(const ApiParams &p)
{
    static const Ranking pace{.value = [](const struct character &c) -> long long {
                                  return (c.points_tot + 1) / (int)((c.total_online_time / TICKS / 60) + 1);
                              },
                              .shown_as = "ppm"};

    return pace.reply(rank_asked(p));
}

/* by deaths and saves, the fewest first */
ApiReply dtop(const ApiParams &p)
{
    static const Ranking deaths{.value = [](const struct character &c) -> long long {
                                    return (long long)c.player.deaths + c.player.times_saved;
                                },
                                .lower_wins = true,
                                .shown_as = "deaths_saves"};

    return deaths.reply(rank_asked(p));
}

/* how rich somebody is, in words; nullptr: not worth a word */
const char *wealth_of(const struct character &c)
{
    const int money = (c.gold + c.player.bank) / 100;

    return money > 1000000  ? "extremely rich"
           : money > 100000 ? "very rich"
           : money > 10000  ? "rich"
           : money > 1000   ? "fairly rich"
                            : nullptr;
}

/* by whom he killed: those above his rank, at it, below it */
const char *bravery_of(const struct character &c)
{
    return c.player.kills_above > c.player.kills_at + c.player.kills_below   ? "very brave"
           : c.player.kills_above + c.player.kills_at > c.player.kills_below ? "brave"
                                                                             : "cautious";
}

ApiReply char_page(int cn)
{
    if (cn <= 0 || cn >= MAXCHARS || !Character(cn).is_player()) {
        return {404, JsonObject().text("error", "no such player").str()};
    }
    const struct character &c = Character(cn).rec();
    const bool god = (c.flags & CF_GOD) != 0;
    JsonObject o;

    o.integer("cn", cn).text("name", field(c.name)).text("rank", rank_name[Ranks::rank_of(c.points_tot)]);
    o.text("description", field(c.description)).text("gender", (c.kindred & KIN_MALE) ? "he" : "she").yes("god", god);
    if (!god) {
        o.integer("deaths", c.player.deaths).integer("saves", c.player.times_saved);
        o.integer("labyrinth", c.player.gorge_solved).text("bravery", bravery_of(c));
        if (const char *wealth = wealth_of(c)) {
            o.text("wealth", wealth);
        } else {
            o.null("wealth");
        }
        if (c.kindred & KIN_PURPLE) {
            o.integer("purple_kills", c.player.player_kills);
        }
    }
    return {200, o.str()};
}

ApiReply effects(const ApiParams &)
{
    std::vector<std::string> e;

    for (int n = 0; n < MAXEFFECT; n++) {
        const struct effect &f = Effect(n).rec();

        if (f.used == USE_ACTIVE) {
            e.push_back(JsonObject()
                                .integer("nr", n)
                                .integer("type", f.type)
                                .integer("duration", f.duration)
                                .numbers("data", {f.data[0], f.data[1], f.data[2]})
                                .str());
        }
    }
    return list("effects", e);
}

const struct {
    const char *name;
    ApiReply (*answer)(const ApiParams &params);
} pages[] = {{"status", status}, {"who", who},   {"gods", gods}, {"staff", staff},
             {"top", top},       {"xtop", xtop}, {"dtop", dtop}, {"effects", effects}};

} // namespace

ApiReply web_api(const std::string &what, const ApiParams &params)
{
    for (const auto &p : pages) {
        if (what == p.name) {
            return p.answer(params);
        }
    }
    if (what.rfind("char/", 0) == 0) {
        return char_page(atoi(what.c_str() + 5));
    }
    return {404, JsonObject().text("error", "no such API").str()};
}
