/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Messages: to one character (Character::log, notify, call_for_help),
   around a place (Map::area_*), to groups wherever they are (Announcer). */

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "core/server.h"
#include "core/helper.h"
#include "net/connection.h"
#include "core/entity.h"
#include "app/game.h"
#include "Common/envelope.h"
#include "game/npc/brains/npc_brain.h"

#define AREASIZE   12
#define SPIRALSIZE ((2 * AREASIZE + 1) * (2 * AREASIZE + 1))

/* CS, 991113: Support for outwardly spiralling area with a single loop */
/* The offsets from a given location that form a spiral starting from a
   central point, where the offset is 0: N, then W, S, E and N around each
   ring out to AREASIZE. */
static constexpr std::array<int, SPIRALSIZE> make_spiral(void)
{
    std::array<int, SPIRALSIZE> spiral{};
    int j, dist;
    int point = 0; // offset in array

    spiral[point] = 0;
    for (dist = 1; dist <= AREASIZE; dist++) {
        spiral[++point] = -MAPX; // N
        for (j = 2 * dist - 1; j; j--) {
            spiral[++point] = -1; // W
        }
        for (j = 2 * dist; j; j--) {
            spiral[++point] = MAPX; // S
        }
        for (j = 2 * dist; j; j--) {
            spiral[++point] = 1; // E
        }
        for (j = 2 * dist; j; j--) {
            spiral[++point] = -MAPX; // N
        }
    }
    return spiral;
}

static constexpr std::array<int, SPIRALSIZE> areaspiral = make_spiral();

/* FNV-1a over the offsets */
static constexpr unsigned long long spiral_digest(void)
{
    unsigned long long h = 0xcbf29ce484222325ULL;

    for (int offset : areaspiral) {
        h = (h ^ (unsigned long long)(unsigned)offset) * 0x100000001b3ULL;
    }
    return h;
}
/* the table the old code filled in at its first use */
static_assert(spiral_digest() == 12285526274453749391ULL);

/* ---- one character ---- */

void Character::log_text(int font, const char *text) const
{
    int n, len, pnr;

    pnr = rec().connection;
    if (pnr < 1 || pnr >= MAXPLAYER) {
        return;
    }

    if (game().net.connection(pnr).usnr != (unsigned int)nr()) {
        rec().connection = 0;
        return;
    }

    len = strlen(text);

    /* the line in pieces of up to 120 characters */
    for (n = 0; n < len; n += 120) {
        merc_Envelope e = merc_Envelope_init_zero;

        e.which_body = merc_Envelope_log_tag;
        e.body.log.font = font;
        memcpy(e.body.log.text, text + n, min(120, len - n));
        e.body.log.more = n + 120 < len;
        xsend_message(pnr, e);
    }
}

void Character::log(int font, const char *format, ...) const
{
    va_list args;
    char buf[1024];

    if (!rec().connection && rec().temp != CT_LGUARD) {
        return;
    }

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    log_text(font, buf);
    va_end(args);
}

void Character::notify(int type, int dat1, int dat2, int dat3, int dat4) const
{
    // call driver dependend handler here:
    // if it handles the case, we should return.
    // otherwise we use the following defaults:

    if (rec().stunned) {
        return; // stunned players don't get messages...
    }
    // players have no brain; a dead NPC's corpse (on its tile during the death mist) reacts to nothing
    if (!is_played() && !is_body()) {
        if (Npc npc = as_npc(); npc && npc_brain(npc).msg(npc, type, dat1, dat2, dat3, dat4)) {
            return;
        }
    }

    switch (type) {
    case NT_GOTHIT:
    case NT_GOTMISS:
        if (!rec().attack_cn && !rec().player.dont_fight_back && // fightback
            rec().misc_action != DR_GIVE) {
            rec().attack_cn = dat1;
        }
        break;
    }
}

// use this one sparingly! It uses quite a bit of computation time!
/* This routine finds the 3 closest NPCs to the one doing the shouting,
   so that they can come to the shouter's rescue or something. */
void Npc::call_for_help() const
{
    const int type = NT_SHOUT, dat1 = nr(), dat2 = rec().npc.shout_code, dat3 = x(), dat4 = y();
    const auto hears = [this](Character co) {
        return !(co == *this) && co->used == USE_ACTIVE && !co.is_body() && !co.is_played() &&
               co->npc.help_code == rec().npc.shout_code;
    };
    const unsigned long long prof = game().profiler.start();

    if (rec().npc.shout_code == 3) { /* only the three closest */
        std::vector<std::pair<int, Character>> near;

        for (int n = 1; n < MAXCHARS; n++) {
            const Character co(n);
            const int dist = abs(x() - co.x()) + abs(y() - co.y());

            if (dist < 99 && hears(co)) {
                near.emplace_back(dist, co);
            }
        }
        std::stable_sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (size_t n = 0; n < near.size() && n < 3; n++) {
            near[n].second.notify(type, dat1, dat2, dat3, dat4);
        }
    } else {
        for (int n = 1; n < MAXCHARS; n++) {
            if (const Character co(n); hears(co)) {
                co.notify(type, dat1, dat2, dat3, dat4);
            }
        }
    }
    game().profiler.stop(6, prof);
}

/* ---- around a place ---- */

/* everybody on the tiles up to `reach` from (xs, ys), row by row: what(character, x, y) */
template <class What> static void each_near(int xs, int ys, int reach, const What &what)
{
    for (int y = max(0, ys - reach); y < min(MAPY, ys + reach + 1); y++) {
        for (int x = max(0, xs - reach); x < min(MAPX, xs + reach + 1); x++) {
            if (const Character cc = Tile(XY2M(x, y)).character()) {
                what(cc, x, y);
            }
        }
    }
}

/* whether what is said around it goes into its log */
static bool has_log(Character c)
{
    return c->connection || c->temp == CT_LGUARD;
}

void Map::area_log(Character skip1, Character skip2, int xs, int ys, int font, const char *format, ...) const
{
    va_list args;
    char buf[1024];
    const unsigned long long prof = game().profiler.start();

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    each_near(xs, ys, 12, [&](Character cc, int, int) {
        if (!(cc == skip1) && !(cc == skip2) && has_log(cc)) {
            cc.log_text(font, buf);
        }
    });
    game().profiler.stop(2, prof);
}

/* whether listener has speaker on its #iignore list, which also blocks
   talk and emotes nearby (gods get through, as for #tell and #shout) */
static bool hard_ignored(Character speaker, Character listener)
{
    return !speaker.has(CF_GOD) && speaker.ignored_by(listener, 1);
}

void Map::area_emote(Character speaker, int xs, int ys, int font, const char *text) const
{
    each_near(xs, ys, 12, [&](Character cc, int, int) {
        if (has_log(cc) && !hard_ignored(speaker, cc)) {
            cc.log_text(font, text);
        }
    });
}

/* CS, 991113: Respect invisibility in 'say'. */
void Map::area_say(Character speaker, int xs, int ys, const char *msg) const
{
    char msg_named[500], msg_invis[500];
    int invis = 0;
    Npc npcs[20];
    int cnt = 0;
    int j, m;
    unsigned long long prof;

    prof = game().profiler.start();

    snprintf(msg_named, sizeof(msg_named), "%.30s: \"%.300s\"\n", speaker->name, msg);
    if (speaker.is_invisible()) {
        invis = 1;
        snprintf(msg_invis, sizeof(msg_invis), "Somebody says: \"%.300s\"\n", msg);
    }
    m = XY2M(xs, ys); // starting point
    for (j = 0; j < SPIRALSIZE; j++) {
        m += areaspiral[j];
        if (m < 0 || m >= (MAPX * MAPY)) {
            continue;
        }
        Character cc = Tile(m).character();
        if (!cc.sane()) {
            continue;
        }
        if (cc.is_played()) // listener is a player
        {
            if (hard_ignored(speaker, cc)) {
                continue;
            }
            if (!invis || speaker.invis_level() <= cc.invis_level()) {
                cc.log_text(3, msg_named); // talker visible to listener
            } else {
                cc.log_text(3, msg_invis); // talker invis
            }
        } else // listener is NPC: Store in list for second pass
        {      // DB: note: this should be changed for staff/god NPCs
            // a dead NPC's corpse (on its tile during the death mist) hears nothing
            if (!invis && !cc.is_body() && cnt < (int)ARRAYSIZE(npcs)) // NPCs pretend not to hear invis people
            {
                if (j < 169) // don't address mobs outside radius 6
                {
                    npcs[cnt++] = cc.as_npc(); /* not a player, a usurper or a corpse: an NPC */
                }
            }
        }
    }
    for (j = 0; j < cnt; j++) {
        if (npcs[j].sees(speaker)) {
            npcs[j].hear(speaker, msg);
        }
    }
    game().profiler.stop(3, prof);
}

void Map::area_sound(Character skip1, Character skip2, int xs, int ys, int nr) const
{
    const unsigned long long prof = game().profiler.start();

    each_near(xs, ys, 8, [&](Character cc, int x, int y) {
        if (cc == skip1 || cc == skip2 || !cc->connection) {
            return;
        }
        const int dx = xs - x, dy = ys - y, side = dx + dy; /* on his screen: below 0 to the left */
        const int volume = max(-5000, -150 - (dx * dx + dy * dy) * 30);

        cc.play_sound(nr, volume, side < 0 ? -500 : side > 0 ? 500 : 0);
    });
    game().profiler.stop(4, prof);
}

void Map::area_notify(Character skip1, Character skip2, int xs, int ys, int type, int dat1, int dat2, int dat3,
                      int dat4) const
{
    const unsigned long long prof = game().profiler.start();

    each_near(xs, ys, AREASIZE, [&](Character cc, int, int) {
        if (!(cc == skip1) && !(cc == skip2)) {
            cc.notify(type, dat1, dat2, dat3, dat4);
        }
    });
    game().profiler.stop(5, prof);
}

void Map::notice_see(Character who) const
{
    area_notify(who, Character(), who->x, who->y, NT_SEE, who.nr(), 0, 0, 0);
}
void Map::notice_see_hit(Character attacker, Character victim) const
{
    area_notify(attacker, victim, attacker->x, attacker->y, NT_SEEHIT, attacker.nr(), victim.nr(), 0, 0);
}
void Map::notice_see_miss(Character attacker, Character victim) const
{
    area_notify(attacker, victim, attacker->x, attacker->y, NT_SEEMISS, attacker.nr(), victim.nr(), 0, 0);
}
void Map::notice_see_kill(Character killer, Character victim) const
{
    area_notify(killer, victim, killer->x, killer->y, NT_SEEKILL, killer.nr(), victim.nr(), 0, 0);
}
void Map::notice_hit_me(Character who, int x, int y) const
{
    area_notify(who, Character(), x, y, NT_HITME, who.nr(), 0, 0, 0);
}

/* ---- groups, wherever they are ---- */

namespace {

/* sends the text to every player who hears it, in font */
void tell_players(bool (*hears)(Character c), int font, const char *text)
{
    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);
        if (c->connection && hears(c)) {
            c.log_text(font, text);
        }
    }
}

/* the staff, imps and usurpers, unless they turned staff talk off */
bool hears_staff_talk(Character c)
{
    return c.has(CF_STAFF | CF_IMP | CF_USURP) && !c.has(CF_NOSTAFF);
}

/* the imps and usurpers */
bool hears_imp_talk(Character c)
{
    return c.has(CF_IMP | CF_USURP);
}

} // namespace

void Announcer::staff(int font, const char *format, ...) const
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    tell_players(hears_staff_talk, font, buf);
    va_end(args);
}

void Announcer::imps(int font, const char *format, ...) const
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);
    tell_players(hears_imp_talk, font, buf);
    va_end(args);
}

/* CS, 991113: #NOWHO and visibility levels */
/* A level conscious variant of staff() */
void Announcer::admins(Character source, const char *format, ...) const
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsnprintf(buf, sizeof(buf), format, args);

    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);
        /* various tests to exclude listeners */
        if (!c->connection) {
            continue; // not a player
        }
        if (!c.has(CF_STAFF | CF_IMP | CF_USURP)) {
            continue; // only to staffers and QMs
        }
        if (source.has(CF_INVISIBLE | CF_NOWHO) && // privacy wanted
            source.invis_level() > Character(n).invis_level()) {
            continue; // and source outranks listener
        }
        c.log_text(2, buf);
    }
    va_end(args);
}

/* CS, 991205: Players see new arrivals */
/* to all players, in <font>: announce() and caution() */
static void __attribute__((format(printf, 4, 0))) to_players(Character source, Character author, int font,
                                                             const char *format, va_list args)
{
    char buf_anon[1024];
    char buf_named[1024];

    vsnprintf(buf_anon, sizeof(buf_anon), format, args);
    if (author) {
        // was an unbounded sprintf; same text whenever it fitted, cut otherwise
        snprintf(buf_named, sizeof(buf_named), "[%.39s] %.*s", author->name,
                 (int)(sizeof(buf_named) - 4 - strnlen(author->name, 39)), buf_anon);
    } else {
        copy_text(buf_named, buf_anon);
    }

    for (int n = 1; n < MAXCHARS; n++) {
        Character c(n);
        /* various tests to exclude listeners */
        if (!c->connection && c->temp != CT_LGUARD) {
            continue; // not a player
        }
        if (source.has(CF_INVISIBLE | CF_NOWHO) && // privacy wanted
            source.invis_level() > Character(n).invis_level()) {
            continue; // and source outranks listener
        }
        if (source && (source.invis_level() <= Character(n).invis_level())) {
            c.log_text(font, buf_named);
        } else {
            c.log_text(font, buf_anon);
        }
    }
}

void Announcer::announce(Character source, Character author, const char *format, ...) const
{
    va_list args;

    if (!*format) {
        return;
    }
    va_start(args, format);
    to_players(source, author, 2, format, args);
    va_end(args);
}

void Announcer::caution(Character source, Character author, const char *format, ...) const
{
    va_list args;

    if (!*format) {
        return;
    }
    va_start(args, format);
    to_players(source, author, 0, format, args);
    va_end(args);
}
