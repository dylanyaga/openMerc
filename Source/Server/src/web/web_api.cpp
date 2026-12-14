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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#include "web/web_api.h"
#include "core/server.h"
#include "core/helper.h"
#include "Common/quote.h"

namespace {

/* info.cgi's "Top CPU Usage" ranks every character by this slot (what each
   kind of character keeps there today differs: see chardata.h, slot 98) */
const int HOG_SLOT = 98;
const int MAX_LISTED = 50, TOP = 25;

/* a JSON string from the game's bytes (single-byte text: bytes from 0x80
   are taken as Latin-1) */
std::string jstr(const char *s, size_t max)
{
    size_t n = 0;

    while (n < max && s[n]) { /* up to the NUL or max */
        n++;
    }
    return quote_bytes((const unsigned char *)s, n, JSON_ESCAPE);
}

std::string jnum(double v)
{
    char buf[64];

    if (!std::isfinite(v)) {
        return "0";
    }
    snprintf(buf, sizeof(buf), "%.4f", v);
    return buf;
}

const char *racename(int kin)
{
    if (kin & KIN_MERCENARY) {
        return "Mercenary";
    }
    if (kin & KIN_TEMPLAR) {
        return "Templar";
    }
    if (kin & KIN_HARAKIM) {
        return "Harakim";
    }
    if (kin & KIN_SEYAN_DU) {
        return "Seyan'Du";
    }
    if (kin & KIN_ARCHTEMPLAR) {
        return "Archtemplar";
    }
    if (kin & KIN_ARCHHARAKIM) {
        return "Archharakim";
    }
    if (kin & KIN_SORCERER) {
        return "Sorcerer";
    }
    if (kin & KIN_WARRIOR) {
        return "Warrior";
    }
    return "Monster";
}

/* "active" as the lists show it: online and not hidden */
bool shown_active(int cn)
{
    return Character(cn)->used == USE_ACTIVE && !Character(cn).has(CF_INVISIBLE | CF_NOWHO);
}

/* one entry of a player list; <extra> = more "key": value pairs */
std::string entry(int cn, bool active, const std::string &extra = "")
{
    const struct character &c = Character(cn).rec();

    return "{\"cn\":" + std::to_string(cn) + ",\"name\":" + jstr(c.name, sizeof(c.name)) +
           ",\"race\":" + jstr(racename(c.kindred), 40) +
           ",\"rank\":" + jstr(rank_name[Ranks::rank_of(c.points_tot)], 40) +
           ",\"active\":" + (active ? "true" : "false") + extra + "}";
}

std::string list(const char *key, const std::vector<std::string> &entries)
{
    std::string out = "{\"" + std::string(key) + "\":[";

    for (size_t i = 0; i < entries.size(); i++) {
        out += (i ? "," : "") + entries[i];
    }
    return out + "]}";
}

bool listed_player(int n)
{
    const struct character &c = Character(n).rec();

    return c.used != USE_EMPTY && (c.flags & CF_PLAYER);
}

/* info.cgi's top-25 insertion: a higher (or, with lower_wins, lower) value
   goes before the first worse one; equal values keep their order. An empty
   place counts as -1 (lower_wins: 99999999), as info.cgi filled them, so a
   value must beat that to get in. */
void insert_top(std::vector<std::pair<long long, int>> &top, long long value, int cn, bool lower_wins)
{
    for (size_t m = 0; m < (size_t)TOP; m++) {
        long long there = m < top.size() ? top[m].first : (lower_wins ? 99999999 : -1);

        if (lower_wins ? value < there : value > there) {
            top.insert(top.begin() + (long)m, {value, cn});
            if (top.size() > (size_t)TOP) {
                top.pop_back();
            }
            return;
        }
    }
}

ApiReply status(void)
{
    const struct global &g = *game().world.globals.data();
    time_t t = time(NULL);
    const double allowed_gb = 35.0;
    double allowed = (double)(t - g.transfer_reset_time) * (allowed_gb / 30 / 24 / 60 / 60);
    double traffic = (g.recv + g.send) / (1024.0 * 1024 * 1024);
    int day = g.mdday % 28 + 1;
    const char *moon = day == 1 ? "new" : day < 15 ? "growing" : day == 15 ? "full" : "dwindling";
    char time_buf[16];
    std::string out = "{";

    snprintf(time_buf, sizeof(time_buf), "%d:%02d", g.mdtime / 3600, (g.mdtime / 60) % 60);
    out += "\"characters\":" + std::to_string(g.character_cnt) +
           ",\"characters_percent\":" + jnum(100.0 / MAXCHARS * g.character_cnt) +
           ",\"awake\":" + std::to_string(g.awake) +
           ",\"awake_percent\":" + jnum(g.character_cnt ? 100.0 / g.character_cnt * g.awake : 0) +
           ",\"items\":" + std::to_string(g.item_cnt) + ",\"items_percent\":" + jnum(100.0 / MAXITEM * g.item_cnt) +
           ",\"effects\":" + std::to_string(g.effect_cnt) +
           ",\"effects_percent\":" + jnum(100.0 / MAXEFFECT * g.effect_cnt) +
           ",\"traffic_allowed_gb\":" + jnum(allowed) + ",\"traffic_gb\":" + jnum(traffic) +
           ",\"traffic_percent\":" + jnum(allowed > 0 ? 100.0 / allowed * traffic : 0) +
           ",\"cpu_current\":" + std::to_string(g.load) + ",\"cpu_average\":" + jnum(g.load_avg / 100.0) +
           ",\"uptime_seconds\":" + std::to_string(g.uptime / TICKS) +
           ",\"players_online\":" + std::to_string(g.players_online) + ",\"players_average\":" +
           jnum(g.uptime && g.total_online_time ? (double)g.total_online_time / (double)g.uptime : 0) +
           ",\"waiting\":" + std::to_string(g.queuesize > 0 ? g.queuesize : 0) +
           ",\"free_slots\":" + std::to_string(g.queuesize > 0 ? 0 : -g.queuesize) +
           ",\"day\":" + std::to_string(g.mdday) + ",\"year\":" + std::to_string(g.mdyear) +
           ",\"time\":" + jstr(time_buf, sizeof(time_buf)) + ",\"moon\":" + jstr(moon, 16) + ",\"up\":true}";
    return ApiReply{200, out};
}

ApiReply who(void)
{
    std::vector<std::string> e;

    for (int n = 1; n < MAXCHARS && (int)e.size() < MAX_LISTED; n++) {
        const struct character &c = Character(n).rec();

        if (c.used != USE_ACTIVE || !(c.flags & CF_PLAYER) || (c.flags & (CF_INVISIBLE | CF_NOLIST | CF_NOWHO))) {
            continue;
        }
        e.push_back(entry(n, c.used == USE_ACTIVE));
    }
    return ApiReply{200, list("players", e)};
}

ApiReply gods_or_staff(bool gods)
{
    std::vector<std::string> e;

    for (int n = 1; n < MAXCHARS && (int)e.size() < MAX_LISTED; n++) {
        const struct character &c = Character(n).rec();

        if (!listed_player(n)) {
            continue;
        }
        if (gods ? (!(c.flags & CF_GOD) || (c.flags & CF_NOLIST)) : ((c.flags & CF_GOD) || !(c.flags & CF_STAFF))) {
            continue;
        }
        e.push_back(entry(n, shown_active(n)));
    }
    return ApiReply{200, list("players", e)};
}

/* the players top/xtop/dtop consider */
bool rankable(int n, int srank)
{
    const struct character &c = Character(n).rec();

    return listed_player(n) && !(c.flags & (CF_GOD | CF_NOLIST)) && (!srank || Ranks::rank_of(c.points_tot) == srank);
}

/* a ranking of the rankable players by value, the best first (srank: only
   that rank, 0: all) */
struct Ranking {
    /* what a player is ranked by */
    long long (*value)(const struct character &c);
    /* the lower value is the better one */
    bool lower_wins = false;
    /* the JSON field each entry shows the value in; nullptr: no field */
    const char *field = nullptr;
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
    for (auto &b : best) {
        if (field) {
            e.push_back(entry(b.second, shown_active(b.second),
                              std::string(",\"") + field + "\":" + std::to_string(b.first)));
        } else {
            e.push_back(entry(b.second, shown_active(b.second)));
        }
    }
    return ApiReply{200, list("players", e)};
}

/* top: by experience */
const Ranking points_ranking{.value = [](const struct character &c) -> long long { return c.points_tot; }};

/* xtop: by experience per minute online */
const Ranking pace_ranking{.value = [](const struct character &c) -> long long {
                               int ppm = (c.points_tot + 1) / (int)((c.total_online_time / TICKS / 60) + 1);
                               return ppm;
                           },
                           .field = "ppm"};

/* dtop: by deaths and saves, the fewest first */
const Ranking deaths_ranking{.value = [](const struct character &c) -> long long {
                                 return (long long)c.data[CHD_DEATHS] + c.data[CHD_SAVED];
                             },
                             .lower_wins = true,
                             .field = "deaths_saves"};

ApiReply top(void)
{
    return points_ranking.reply(0);
}

ApiReply xtop(int srank)
{
    return pace_ranking.reply(srank);
}

ApiReply dtop(int srank)
{
    return deaths_ranking.reply(srank);
}

ApiReply char_page(int cn)
{
    if (cn <= 0 || cn >= MAXCHARS || !Character(cn).is_player()) {
        return ApiReply{404, "{\"error\":\"no such player\"}"};
    }
    const struct character &c = Character(cn).rec();
    std::string out = "{\"cn\":" + std::to_string(cn) + ",\"name\":" + jstr(c.name, sizeof(c.name)) +
                      ",\"rank\":" + jstr(rank_name[Ranks::rank_of(c.points_tot)], 40) +
                      ",\"description\":" + jstr(c.description, sizeof(c.description)) +
                      ",\"gender\":" + jstr((c.kindred & KIN_MALE) ? "he" : "she", 4) +
                      ",\"god\":" + ((c.flags & CF_GOD) ? "true" : "false");

    if (!(c.flags & CF_GOD)) {
        const char *brave;
        int money = (c.gold + c.data[CHD_BANK]) / 100;
        const char *wealth = money > 1000000  ? "extremely rich"
                             : money > 100000 ? "very rich"
                             : money > 10000  ? "rich"
                             : money > 1000   ? "fairly rich"
                                              : nullptr;

        if (c.data[CHD_KILLS_ABOVE] > c.data[CHD_KILLS_AT] + c.data[CHD_KILLS_BELOW]) {
            brave = "very brave";
        } else if (c.data[CHD_KILLS_ABOVE] + c.data[CHD_KILLS_AT] > c.data[CHD_KILLS_BELOW]) {
            brave = "brave";
        } else {
            brave = "cautious";
        }
        out += ",\"deaths\":" + std::to_string(c.data[CHD_DEATHS]) + ",\"saves\":" + std::to_string(c.data[CHD_SAVED]) +
               ",\"labyrinth\":" + std::to_string(c.data[CHD_GORGE]) + ",\"bravery\":" + jstr(brave, 16) +
               ",\"wealth\":" + (wealth ? jstr(wealth, 20) : std::string("null"));
        if (c.kindred & KIN_PURPLE) {
            out += ",\"purple_kills\":" + std::to_string(c.data[CHD_PLAYERKILLS]);
        }
    }
    return ApiReply{200, out + "}"};
}

ApiReply hog(void)
{
    std::vector<std::pair<long long, int>> best;
    std::vector<std::string> e;

    for (int n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used != USE_EMPTY) {
            insert_top(best, Character(n)->data[HOG_SLOT], n, false);
        }
    }
    for (auto &b : best) {
        const struct character &c = Character(b.second).rec();

        e.push_back("{\"cn\":" + std::to_string(b.second) + ",\"name\":" + jstr(c.name, sizeof(c.name)) +
                    ",\"time\":" + std::to_string(b.first) + "}");
    }
    return ApiReply{200, list("characters", e)};
}

ApiReply effects(void)
{
    std::vector<std::string> e;

    for (int n = 0; n < MAXEFFECT; n++) {
        const struct effect &f = Effect(n).rec();

        if (f.used != USE_ACTIVE) {
            continue;
        }
        e.push_back("{\"nr\":" + std::to_string(n) + ",\"type\":" + std::to_string(f.type) +
                    ",\"duration\":" + std::to_string(f.duration) + ",\"data\":[" + std::to_string(f.data[0]) + "," +
                    std::to_string(f.data[1]) + "," + std::to_string(f.data[2]) + "]}");
    }
    return ApiReply{200, list("effects", e)};
}

int param_int(const std::map<std::string, std::string> &p, const char *key)
{
    auto it = p.find(key);

    return it == p.end() ? 0 : atoi(it->second.c_str());
}

} // namespace

ApiReply web_api(const std::string &what, const std::map<std::string, std::string> &params)
{
    if (what == "status") {
        return status();
    }
    if (what == "who") {
        return who();
    }
    if (what == "gods" || what == "staff") {
        return gods_or_staff(what == "gods");
    }
    if (what == "top") {
        return top();
    }
    if (what == "xtop") {
        return xtop(param_int(params, "rank"));
    }
    if (what == "dtop") {
        return dtop(param_int(params, "rank"));
    }
    if (what.rfind("char/", 0) == 0) {
        return char_page(atoi(what.c_str() + 5));
    }
    if (what == "hog") {
        return hog();
    }
    if (what == "effects") {
        return effects();
    }
    return ApiReply{404, "{\"error\":\"no such API\"}"};
}
