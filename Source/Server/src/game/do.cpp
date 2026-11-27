/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE
#endif
#ifndef __USE_XOPEN
#define __USE_XOPEN
#endif
#include <unistd.h>
#include <crypt.h>
#include <math.h>

#include <array>

#include "core/server.h"
#include "app/config.h"
#include "app/game.h"

#define KILLERONLY

#define AREASIZE   12
#define SPIRALSIZE ((2 * AREASIZE + 1) * (2 * AREASIZE + 1))

int do_is_ignore(int cn, int co, int flag);
void do_look_player_depot(int cn, char *cv);
void do_look_player_inventory(int cn, char *cv);
void do_look_player_equipment(int cn, char *cv);
void do_steal_player(int cn, char *cv, char *ci);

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

void do_area_log(int cn, int co, int xs, int ys, int font, const char *format,
                 ...) // cn,co are the only ones NOT to get the message
{
    int x, y, cc, m;
    va_list args;
    char buf[1024];
    unsigned long long prof;

    prof = game().profiler.start();

    va_start(args, format);
    vsprintf(buf, format, args);
    va_end(args);

    for (y = max(0, ys - 12); y < min(MAPY, ys + 13); y++) {
        m = y * MAPX;
        for (x = max(0, xs - 12); x < min(MAPX, xs + 13); x++) {
            if ((cc = world.map[x + m].ch) != 0) {
                if (cc != cn && cc != co) {
                    if (!world.chars[cc].player && world.chars[cc].temp != CT_LGUARD) {
                        continue;
                    }
                    do_log(cc, font, buf);
                }
            }
        }
    }
    game().profiler.stop(2, prof);
}

/* CS, 991113: Respect invisibility in 'say'. */
void do_area_say1(int cn, int xs, int ys, const char *msg)
{
    char msg_named[500], msg_invis[500];
    int invis = 0;
    int npcs[20], cnt = 0;
    int j, m, cc;
    unsigned long long prof;

    prof = game().profiler.start();

    sprintf(msg_named, "%.30s: \"%.300s\"\n", world.chars[cn].name, msg);
    if (IS_INVISIBLE(cn)) {
        invis = 1;
        sprintf(msg_invis, "Somebody says: \"%.300s\"\n", msg);
    }
    m = XY2M(xs, ys); // starting point
    for (j = 0; j < SPIRALSIZE; j++) {
        m += areaspiral[j];
        if (m < 0 || m >= (MAPX * MAPY)) {
            continue;
        }
        cc = world.map[m].ch;
        if (!IS_SANECHAR(cc)) {
            continue;
        }
        if (world.chars[cc].flags & (CF_PLAYER | CF_USURP)) // listener is a player
        {
            if (!invis || invis_level(cn) <= invis_level(cc)) {
                do_log(cc, 3, msg_named); // talker visible to listener
            } else {
                do_log(cc, 3, msg_invis); // talker invis
            }
        } else                                        // listener is NPC: Store in list for second pass
        {                                             // DB: note: this should be changed for staff/god NPCs
            if (!invis && cnt < (int)ARRAYSIZE(npcs)) // NPCs pretend not to hear invis people
            {
                if (j < 169) // don't address mobs outside radius 6
                {
                    npcs[cnt++] = cc;
                }
            }
        }
    }
    for (j = 0; j < cnt; j++) {
        if (do_char_can_see(npcs[j], cn)) {
            npc_hear(npcs[j], cn, msg);
        }
    }
    game().profiler.stop(3, prof);
}

void do_area_sound(int cn, int co, int xs, int ys, int nr)
{
    int x, y, cc, s, m;
    int xvol, xpan;
    unsigned long long prof;

    prof = game().profiler.start();
    for (y = max(0, ys - 8); y < min(MAPY, ys + 9); y++) {
        m = y * MAPX;
        for (x = max(0, xs - 8); x < min(MAPX, xs + 9); x++) {
            if ((cc = world.map[x + m].ch) != 0) {
                if (cc != cn && cc != co) {
                    if (!world.chars[cc].player) {
                        continue;
                    }
                    s = ys - y + xs - x;
                    if (s < 0) {
                        xpan = -500;
                    } else if (s > 0) {
                        xpan = 500;
                    } else {
                        xpan = 0;
                    }

                    s = ((ys - y) * (ys - y) + (xs - x) * (xs - x)) * 30;

                    xvol = -150 - s;
                    if (xvol < -5000) {
                        xvol = -5000;
                    }
                    char_play_sound(cc, nr, xvol, xpan);
                }
            }
        }
    }
    game().profiler.stop(4, prof);
}

void do_notify_char(int cn, int type, int dat1, int dat2, int dat3, int dat4)
{
    driver_msg(cn, type, dat1, dat2, dat3, dat4);
}

void do_area_notify(int cn, int co, int xs, int ys, int type, int dat1, int dat2, int dat3, int dat4)
{
    int x, y, cc, m;
    unsigned long long prof;

    prof = game().profiler.start();

    for (y = max(0, ys - AREASIZE); y < min(MAPY, ys + AREASIZE + 1); y++) {
        m = y * MAPX;
        for (x = max(0, xs - AREASIZE); x < min(MAPX, xs + AREASIZE + 1); x++) {
            if ((cc = world.map[x + m].ch) != 0) {
                if (cc != cn && cc != co) {
                    do_notify_char(cc, type, dat1, dat2, dat3, dat4);
                }
            }
        }
    }
    game().profiler.stop(5, prof);
}

// use this one sparingly! It uses quite a bit of computation time!
/* This routine finds the 3 closest NPCs to the one doing the shouting,
   so that they can come to the shouter's rescue or something. */
void do_npc_shout(int cn, int type, int dat1, int dat2, int dat3, int dat4)
{
    int co, dist;
    int best[3] = {99, 99, 99}, bestn[3] = {0, 0, 0};
    unsigned long long prof;

    prof = game().profiler.start();
    if (world.chars[cn].data[NPD_SHOUTCODE] == 3) {
        for (co = 1; co < MAXCHARS; co++) {
            if (co != cn && world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & CF_BODY)) {
                if (world.chars[co].flags & (CF_PLAYER | CF_USURP)) {
                    continue;
                }
                if (world.chars[co].data[NPD_HELPCODE] != world.chars[cn].data[NPD_SHOUTCODE]) {
                    continue;
                }
                dist = abs(world.chars[cn].x - world.chars[co].x) + abs(world.chars[cn].y - world.chars[co].y);
                if (dist < best[0]) {
                    best[2] = best[1];
                    best[1] = best[0];
                    bestn[2] = bestn[1];
                    bestn[1] = bestn[0];
                    best[0] = dist;
                    bestn[0] = co;
                } else if (dist < best[1]) {
                    best[2] = best[1];
                    bestn[2] = bestn[1];
                    best[1] = dist;
                    bestn[1] = co;
                } else if (dist < best[2]) {
                    best[2] = dist;
                    bestn[2] = co;
                }
            }
        }

        if (bestn[0]) {
            do_notify_char(bestn[0], type, dat1, dat2, dat3, dat4);
        }
        if (bestn[1]) {
            do_notify_char(bestn[1], type, dat1, dat2, dat3, dat4);
        }
        if (bestn[2]) {
            do_notify_char(bestn[2], type, dat1, dat2, dat3, dat4);
        }
    } else {
        for (co = 1; co < MAXCHARS; co++) {
            if (co != cn && world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & CF_BODY)) {
                if (world.chars[co].flags & (CF_PLAYER | CF_USURP)) {
                    continue;
                }
                if (world.chars[co].data[NPD_HELPCODE] != world.chars[cn].data[NPD_SHOUTCODE]) {
                    continue;
                }
                do_notify_char(co, type, dat1, dat2, dat3, dat4);
            }
        }
    }
    game().profiler.stop(6, prof);
}

void do_log(int cn, int font, char *text)
{
    int n = 0, len, nr;
    unsigned char buf[16] = {};

    nr = world.chars[cn].player;
    if (nr < 1 || nr >= MAXPLAYER) {
        return;
    }

    if (player[nr].usnr != (unsigned int)cn) {
        world.chars[cn].player = 0;
        return;
    }

    len = strlen(text);

    /* 15 bytes of text per packet; the last one is padded with zeros (it
	   used to copy whatever followed the text, maybe past its end) */
    while (n < len) {
        buf[0] = SV_LOG + font;
        memset(buf + 1, 0, 15);
        memcpy(buf + 1, text + n, min(15, len - n));
        xsend(world.chars[cn].player, buf, 16);

        n += 15;
    }
}

void do_char_log(int cn, int font, const char *format, ...)
{
    va_list args;
    char buf[1024];

    if (!world.chars[cn].player && world.chars[cn].temp != CT_LGUARD) {
        return;
    }

    va_start(args, format);
    vsprintf(buf, format, args);
    do_log(cn, font, buf);
    va_end(args);
}

void do_staff_log(int font, const char *format, ...)
{
    va_list args;
    char buf[1024];
    int n;

    va_start(args, format);
    vsprintf(buf, format, args);

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].player && (world.chars[n].flags & (CF_STAFF | CF_IMP | CF_USURP)) &&
            !(world.chars[n].flags & CF_NOSTAFF)) {
            do_log(n, font, buf);
        }
    }
    va_end(args);
}

/* CS, 991113: #NOWHO and visibility levels */
/* A level conscious variant of do_staff_log() */
void do_admin_log(int source, const char *format, ...)
{
    va_list args;
    char buf[1024];
    int n;

    va_start(args, format);
    vsprintf(buf, format, args);

    for (n = 1; n < MAXCHARS; n++) {
        /* various tests to exclude listeners (n) */
        if (!world.chars[n].player) {
            continue; // not a player
        }
        if (!(world.chars[n].flags & (CF_STAFF | CF_IMP | CF_USURP))) {
            continue; // only to staffers and QMs
        }
        if ((world.chars[source].flags & (CF_INVISIBLE | CF_NOWHO)) && // privacy wanted
            invis_level(source) > invis_level(n)) {
            continue; // and source outranks listener
        }
        do_log(n, 2, buf);
    }
    va_end(args);
}

/* CS, 991205: Players see new arrivals */
/* Announcement to all players */
void do_announce(int source, int author, const char *format, ...)
{
    va_list args;
    char buf_anon[1024];
    char buf_named[1024];
    int n;

    if (!*format) {
        return;
    }

    va_start(args, format);
    vsnprintf(buf_anon, sizeof(buf_anon), format, args);
    if (author) {
        // was an unbounded sprintf; same text whenever it fitted, cut otherwise
        snprintf(buf_named, sizeof(buf_named), "[%.39s] %.*s", world.chars[author].name,
                 (int)(sizeof(buf_named) - 4 - strnlen(world.chars[author].name, 39)), buf_anon);
    } else {
        strcpy(buf_named, buf_anon);
    }

    for (n = 1; n < MAXCHARS; n++) {
        /* various tests to exclude listeners (n) */
        if (!world.chars[n].player && world.chars[n].temp != CT_LGUARD) {
            continue; // not a player
        }
        if ((world.chars[source].flags & (CF_INVISIBLE | CF_NOWHO)) && // privacy wanted
            invis_level(source) > invis_level(n)) {
            continue; // and source outranks listener
        }
        if ((source != 0) && (invis_level(source) <= invis_level(n))) {
            do_log(n, 2, buf_named);
        } else {
            do_log(n, 2, buf_anon);
        }
    }
    va_end(args);
}

void do_caution(int source, int author, const char *format, ...)
{
    va_list args;
    char buf_anon[1024];
    char buf_named[1024];
    int n;

    if (!*format) {
        return;
    }

    va_start(args, format);
    vsnprintf(buf_anon, sizeof(buf_anon), format, args);
    if (author) {
        // was an unbounded sprintf; same text whenever it fitted, cut otherwise
        snprintf(buf_named, sizeof(buf_named), "[%.39s] %.*s", world.chars[author].name,
                 (int)(sizeof(buf_named) - 4 - strnlen(world.chars[author].name, 39)), buf_anon);
    } else {
        strcpy(buf_named, buf_anon);
    }

    for (n = 1; n < MAXCHARS; n++) {
        /* various tests to exclude listeners (n) */
        if (!world.chars[n].player && world.chars[n].temp != CT_LGUARD) {
            continue; // not a player
        }
        if ((world.chars[source].flags & (CF_INVISIBLE | CF_NOWHO)) && // privacy wanted
            invis_level(source) > invis_level(n)) {
            continue; // and source outranks listener
        }
        if ((source != 0) && (invis_level(source) <= invis_level(n))) {
            do_log(n, 0, buf_named);
        } else {
            do_log(n, 0, buf_anon);
        }
    }
    va_end(args);
}

void do_imp_log(int font, const char *format, ...)
{
    va_list args;
    char buf[1024];
    int n;

    va_start(args, format);
    vsprintf(buf, format, args);

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].player && (world.chars[n].flags & (CF_IMP | CF_USURP))) {
            do_log(n, font, buf);
        }
    }
    va_end(args);
}

/* CS, 991204: Match on partial names */
int do_lookup_char(const char *name)
{
    int n;
    char matchname[100];
    int len;
    int bestmatch = 0;
    int quality = 0; // 1 = npc 2 = inactive plr 3 = active plr

    len = strlen(name);
    if (len < 2) {
        return 0;
    }
    sprintf(matchname, "%-.90s", name);

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used != USE_ACTIVE && world.chars[n].used != USE_NONACTIVE) {
            continue;
        }
        if (world.chars[n].flags & CF_BODY) {
            continue;
        }
        if (strncasecmp(world.chars[n].name, matchname, len)) {
            continue;
        }
        if (strlen(world.chars[n].name) == (size_t)len) // perfect match
        {
            bestmatch = n;
            break;
        }
        if (world.chars[n].flags & (CF_PLAYER | CF_USURP)) {
            if (world.chars[n].x != 0) // active plr
            {
                if (quality < 3) {
                    bestmatch = n;
                    quality = 3;
                }
            } else // inactive plr
            {
                if (quality < 2) {
                    bestmatch = n;
                    quality = 2;
                }
            }
        } else // NPC
        {
            if (quality < 1) {
                bestmatch = n;
                quality = 1;
            }
        }
    }
    return bestmatch;
}

/* look up a character by name.
   special case "self" returns the looker. */
int do_lookup_char_self(const char *name, int cn)
{
    if (!strcasecmp(name, "self")) {
        return cn;
    }
    return do_lookup_char(name);
}

int do_is_ignore(int cn, int co, int flag)
{
    int n;

    if (!flag) {
        for (n = 30; n < 39; n++) {
            if (world.chars[co].data[n] == cn) {
                return 1;
            }
        }
    }

    for (n = 50; n < 59; n++) {
        if (world.chars[co].data[n] == cn) {
            return 1;
        }
    }

    return 0;
}

void do_tell(int cn, char *con, char *text)
{
    int co;
    char buf[256];

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to speak, but you only produce a croaking sound.\n");
        return;
    }

    co = do_lookup_char(con);
    if (!co) {
        do_char_log(cn, 0, "Unknown name: %s\n", con);
        return;
    }
    if (!(world.chars[co].flags & (CF_PLAYER)) || world.chars[co].used != USE_ACTIVE ||
        ((world.chars[co].flags & CF_INVISIBLE) && invis_level(cn) < invis_level(co)) ||
        (!(world.chars[cn].flags & CF_GOD) && ((world.chars[co].flags & CF_NOTELL) || do_is_ignore(cn, co, 0)))) {
        do_char_log(cn, 0, "%s is not listening\n", world.chars[co].name);
        return;
    }

    /* CS, 991127: Support for AFK <message> */
    if (world.chars[co].data[CHD_AFK]) {
        if (world.chars[co].text[0][0]) {
            do_char_log(cn, 0, "%s is away from keyboard; Message:\n", world.chars[co].name);
            do_char_log(cn, 3, "  \"%s\"\n", world.chars[co].text[0]);
        } else {
            do_char_log(cn, 0, "%s is away from keyboard.\n", world.chars[co].name);
        }
    }

    if (!text) {
        do_char_log(cn, 0, "I understand that you want to tell %s something. But what?\n", world.chars[co].name);
        return;
    }

    if ((world.chars[cn].flags & CF_INVISIBLE) && invis_level(cn) > invis_level(co)) {
        sprintf(buf, "Somebody tells you: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%s tells you: \"%.200s\"\n", world.chars[cn].name, text);
    }
    do_char_log(co, 3, "%s", buf);

    if (world.chars[co].flags & CF_CCP) {
        ccp_tell(co, cn, text);
    }

    do_char_log(cn, 1, "Told %s: \"%.200s\"\n", world.chars[co].name, text);

    if (cn == co) {
        do_char_log(cn, 1, "Do you like talking to yourself?\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Told %s: \"%s\"", world.chars[co].name, text);
    }
}

void do_notell(int cn)
{
    world.chars[cn].flags ^= CF_NOTELL;

    if (world.chars[cn].flags & CF_NOTELL) {
        do_char_log(cn, 1, "You will no longer hear people #tell you something.\n");
    } else {
        do_char_log(cn, 1, "You will hear if people #tell you something.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set notell to %s", (world.chars[cn].flags & CF_NOTELL) ? "on" : "off");
    }
}

void do_noshout(int cn)
{
    world.chars[cn].flags ^= CF_NOSHOUT;

    if (world.chars[cn].flags & CF_NOSHOUT) {
        do_char_log(cn, 1, "You will no longer hear people #shout.\n");
    } else {
        do_char_log(cn, 1, "You will hear people #shout.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set noshout to %s", (world.chars[cn].flags & CF_NOSHOUT) ? "on" : "off");
    }
}

void do_shout(int cn, char *text)
{
    char buf[256];
    int n;

    if (!text) {
        do_char_log(cn, 0, "Shout. Yes. Shout it will be. But what do you want to shout?\n");
        return;
    }

    if (world.chars[cn].a_end < 50000) {
        do_char_log(cn, 0, "You're too exhausted to shout!\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to shout, but you only produce a croaking sound.\n");
        return;
    }

    world.chars[cn].a_end -= 50000;

    if (world.chars[cn].flags & CF_INVISIBLE) {
        sprintf(buf, "Somebody shouts: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%.30s shouts: \"%.200s\"\n", world.chars[cn].name, text);
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (((world.chars[n].flags & (CF_PLAYER | CF_USURP)) || world.chars[n].temp == CT_LGUARD) &&
            world.chars[n].used == USE_ACTIVE &&
            ((!(world.chars[n].flags & CF_NOSHOUT) && !do_is_ignore(cn, n, 0)) || (world.chars[cn].flags & CF_GOD))) {
            do_char_log(n, 3, "%s", buf);
            if (world.chars[n].flags & CF_CCP) {
                ccp_shout(n, cn, text);
            }
        }
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Shouts \"%s\"", text);
    }
}

void do_itell(int cn, char *text)
{
    int co;

    if (!text) {
        do_char_log(cn, 0, "Imp-Tell. Yes. imp-tell it will be. But what do you want to tell the other imps?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to imp-tell, but you only produce a croaking sound.\n");
        return;
    }

    if ((world.chars[cn].flags & CF_USURP) && IS_SANECHAR(co = world.chars[cn].data[CHD_USURP])) {
        do_imp_log(2, "%.30s (%.30s) imp-tells: \"%.170s\"\n", world.chars[cn].name, world.chars[co].name, text);
    } else {
        do_imp_log(2, "%.30s imp-tells: \"%.200s\"\n", world.chars[cn].name, text);
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "imp-tells \"%s\"", text);
    }
}

void do_stell(int cn, char *text)
{
    if (!text) {
        do_char_log(cn, 0,
                    "Staff-Tell. Yes. staff-tell it will be. But what do you want to tell the other staff members?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to staff-tell, but you only produce a croaking sound.\n");
        return;
    }

    do_staff_log(2, "%.30s staff-tells: \"%.200s\"\n", world.chars[cn].name, text);

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "staff-tells \"%s\"", text);
    }
}

void do_nostaff(int cn)
{
    world.chars[cn].flags ^= CF_NOSTAFF;

    if (world.chars[cn].flags & CF_NOSTAFF) {
        do_char_log(cn, 1, "You will no longer hear people using #stell.\n");
    } else {
        do_char_log(cn, 1, "You will hear people using #stell.\n");
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Set nostaff to %s", (world.chars[cn].flags & CF_NOSTAFF) ? "on" : "off");
    }
}

/* Group tell */
void do_gtell(int cn, char *text)
{
    int n, co, found = 0;

    if (!text) {
        do_char_log(cn, 0,
                    "Group-Tell. Yes. group-tell it will be. But what do you want to tell the other group members?\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to group-tell, but you only produce a croaking sound.\n");
        return;
    }

    for (n = CHD_MINGROUP; n <= CHD_MAXGROUP; n++) {
        if ((co = world.chars[cn].data[n])) {
            if (!isgroup(co, cn)) {
                world.chars[cn].data[n] = 0; // throw out defunct group member
            } else {
                do_char_log(co, 2, "%s group-tells: \"%s\"\n", world.chars[cn].name, text);
                found = 1;
            }
        }
    }
    if (found) {
        do_char_log(cn, 2, "Told the group: \"%s\"\n", text);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "group-tells \"%s\"", text);
        }
    } else {
        do_char_log(cn, 0, "You don't have a group to talk to!\n");
    }
}

void do_help(int cn, char *topic)
{
    //             "!        .         .         .         .        !"
    do_char_log(cn, 1, "The following commands are available:\n");
    do_char_log(cn, 1, " \n");
    do_char_log(cn, 1, "#afk <message>         away from keyboard.\n");
    do_char_log(cn, 1, "#allow <player>        to access your grave.\n");
    do_char_log(cn, 1, "#bow                   you'll bow.\n");
    do_char_log(cn, 1, "#fightback             toggle auto-figtback.\n");
    do_char_log(cn, 1, "#follow <player>|self  you'll follow player.\n");
    do_char_log(cn, 1, "#gold <amount>         get X gold coins.\n");
    do_char_log(cn, 1, "#group <player>        group with player.\n");
    do_char_log(cn, 1, "#gtell <message        tell to your group.\n");
    do_char_log(cn, 1, "#ignore <player>       ignore that player.\n");
    do_char_log(cn, 1, "#iignore <player>      ignore normal talk too.\n");
    do_char_log(cn, 1, "#lag <seconds>         lag control.\n");
    do_char_log(cn, 1, "#noshout               you won't hear shouts.\n");
    do_char_log(cn, 1, "#notell                you won't hear tells.\n");
    do_char_log(cn, 1, "#seen <player>         when last seen here?.\n");
    do_char_log(cn, 1, "#shout <text>          to all players.\n");
    do_char_log(cn, 1, "#skua                  leave purple.\n");
    do_char_log(cn, 1, "#sort <order>          sort inventory.\n");
    do_char_log(cn, 1, "#spellignore           don't attack if spelled.\n");
    do_char_log(cn, 1, "#tell <player> <text>  tells player text.\n");
    do_char_log(cn, 1, "#wave                  you'll wave.\n");
    do_char_log(cn, 1, "#who                   see who's online.\n");
    do_char_log(cn, 1, " \n");

    if (world.chars[cn].flags & (CF_POH_LEADER)) {
        do_char_log(cn, 1, "#poh <player>          add player to POH.\n");
        do_char_log(cn, 1, "#pol <player>          make plr POH leader.\n");
    }

    do_char_log(cn, 1,
                "Most of the commands are toggles. That is, use the same command again to turn off the effect. You can "
                "replace the '#' with '/'.\n");
    do_char_log(cn, 1, " \n");

    if (world.chars[cn].flags & (CF_STAFF | CF_IMP | CF_USURP)) {
        do_char_log(cn, 2, "Staff Commands:\n");
        do_char_log(cn, 2, " \n");
        do_char_log(cn, 2, "#announce <message>    broadcast IMPORTANT msg.\n");
        do_char_log(cn, 2, "#caution <text>        warn the population.\n");
        do_char_log(cn, 2, "#info <player>         identify player.\n");
        do_char_log(cn, 2, "#look <player>         look at player.\n");
        do_char_log(cn, 2, "#stell <text>          tell all staff members.\n");
        do_char_log(cn, 2, " \n");
    }

    if (world.chars[cn].flags & (CF_IMP | CF_USURP)) {
        do_char_log(cn, 3, "Imp Commands:\n");
        do_char_log(cn, 3, " \n");
        do_char_log(cn, 3, "#addban <player>       add plr to ban list.\n");
        do_char_log(cn, 3, "#delban <lineno>       del plr from ban list.\n");
        do_char_log(cn, 3, "#enemy <NPC><char>     make NPC fight char.\n");
        do_char_log(cn, 3, "#enter                 fake enter the game.\n");
        do_char_log(cn, 3, "#exit                  return from #USURP.\n");
        do_char_log(cn, 3, "#force <char><text>    make him act.\n");
        //do_char_log(cn,3,"#gargoyle              turn self into a garg.\n");
        do_char_log(cn, 3, "#goto <char>           go to char.\n");
        do_char_log(cn, 3, "#goto <x> <y>          goto x,y.\n");
        do_char_log(cn, 3, "#goto n|e|s|w <nnn>    goto <nnn> in dir.\n");
        //do_char_log(cn,3,"#grolm                 turn self into a grolm.\n");
        do_char_log(cn, 3, "#itell <text>          tell all imps.\n");
        do_char_log(cn, 3, "#kick <player>         kick player out.\n");
        do_char_log(cn, 3, "#leave                 fake leave the game.\n");
        do_char_log(cn, 3, "#listban               show ban list.\n");
        do_char_log(cn, 3, "#look <player>         look at player.\n");
        do_char_log(cn, 3, "#luck <player> <val>   set players luck.\n");
        do_char_log(cn, 3, "#mark <player> <text>  mark a player with notes.\n");
        do_char_log(cn, 3, "#name <name> <N.Name>  change chars(npcs) names.\n");
        do_char_log(cn, 3, "#nodesc <player>       remove description.\n");
        do_char_log(cn, 3, "#nolist <player>       exempt from top 10.\n");
        do_char_log(cn, 3, "#nostaff               you won't hear #stell.\n");
        do_char_log(cn, 3, "#nowho <player>        not listed in who.\n");
        do_char_log(cn, 3, "#npclist <search>      display list of NPCs.\n");
        do_char_log(cn, 3, "#raise <player> <exp>  give player exps.\n");
        do_char_log(cn, 3, "#respawn <temp-id>     make npcs id respawn.\n");
        do_char_log(cn, 3, "#shutup <player>       make unable to talk.\n");
        do_char_log(cn, 3, "#slap <player>         slap in face.\n");
        do_char_log(cn, 3, "#sprite <player>       change a player's sprite.\n");
        //do_char_log(cn,3,"#summon <name> [<rank> [<which>]]\n");
        do_char_log(cn, 3, "#thrall <name> [<rank>] clone slave.\n");
        do_char_log(cn, 3, "#usurp <ID>            turn self into ID.\n");
        do_char_log(cn, 3, "#write <text>          make scrolls with text.\n");
        do_char_log(cn, 3, " \n");
    }
    if (world.chars[cn].flags & (CF_GOD)) {
        do_char_log(cn, 3, "God Commands:\n");
        do_char_log(cn, 3, " \n");
        //do_char_log(cn,3,"#build <template>       build mode.\n");
        do_char_log(cn, 3, "#create <item template> creating items.\n");
        //do_char_log(cn,3,"#creator <player>       make player a Creator.\n");
        do_char_log(cn, 3, "#ggold <amount>         give money to a player.\n");
        do_char_log(cn, 3, "#god <player>           make player a God.\n");
        do_char_log(cn, 3, "#imp <player> <amount>  make player an Imp.\n");
        do_char_log(cn, 3, "#password <name>        change a plr's passwd.\n");
        do_char_log(cn, 3, "#perase <player>        total player erase.\n");
        do_char_log(cn, 3, "#pol <player>           make player POH leader.\n");
        //do_char_log(cn,3,"#race <player> <temp>   new race for a player(avoid).\n");
        do_char_log(cn, 3, "#save <player>          export login file (export_dir).\n");
        do_char_log(cn, 3, "#send <player> <target> teleport player to target.\n");
        do_char_log(cn, 3, "#staff <player>         make a player staffer.\n");
        do_char_log(cn, 3, "#summon <name> [<rank> [<which>]]\n");
        do_char_log(cn, 3, "#tavern                 log off quickly.\n");
        do_char_log(cn, 3, " \n");
    }
    if (world.chars[cn].flags & (CF_GREATERGOD)) {
        do_char_log(cn, 3, "Greater God Commands:\n");
        do_char_log(cn, 3, " \n");
        do_char_log(cn, 3, "#build <template>       build mode.\n");
        do_char_log(cn, 3, "#creator <player>       make player a Creator.\n");
        do_char_log(cn, 3, "#greatergod <player>    make player a G-God.\n");
        do_char_log(cn, 3, "#lookinv <player>       look for items.\n");
        do_char_log(cn, 3, "#lookdepot <player>     look for items.\n");
        do_char_log(cn, 3, "#lookequip <player>     look for items.\n");
        do_char_log(cn, 3, "#steal <player> <item>  Steal item from player.\n");

        do_char_log(cn, 3, " \n");
    }
}

void do_afk(int cn, char *msg)
{
    if (world.chars[cn].data[CHD_AFK]) {
        do_char_log(cn, 1, "Back.\n");
        world.chars[cn].data[CHD_AFK] = 0;
    } else {
        world.chars[cn].data[CHD_AFK] = 1;
        if (msg != NULL) {
            do_char_log(cn, 1, "Away. Use #afk again to show you're back. Message:\n");
            sprintf(world.chars[cn].text[0], "%-.48s", msg);
            do_char_log(cn, 3, "  \"%s\"\n", world.chars[cn].text[0]);
        } else {
            do_char_log(cn, 1, "Away. Use #afk again to show you're back.\n");
            world.chars[cn].text[0][0] = '\0';
        }
    }
}

void do_mark(int cn, int co, char *msg)
{
    if (!IS_SANEPLAYER(co)) {
        do_char_log(cn, 0, "That's not a player\n");
        return;
    }

    if (!msg) {
        do_char_log(cn, 1, "Removed mark \"%s\" from %s\n", world.chars[co].text[3], world.chars[co].name);
        world.chars[co].text[3][0] = 0;
        return;
    } else {
        strncpy(world.chars[co].text[3], msg, 159);
        world.chars[co].text[3][159] = 0;
        do_char_log(cn, 1, "Marked %s with \"%s\"\n", world.chars[co].name, world.chars[co].text[3]);
        return;
    }
}

void do_allow(int cn, int co)
{
    world.chars[cn].data[CHD_ALLOW] = co;
    if (co) {
        do_char_log(cn, 0, "%s is now allowed to access your grave.\n", world.chars[co].name);
    } else {
        do_char_log(cn, 0, "Nobody may now access your grave.\n");
    }
}

int isgroup(int cn, int co)
{
    int n;

    for (n = 1; n < 10; n++) {
        if (world.chars[cn].data[n] == co) {
            return 1;
        }
    }

    return 0;
}

void do_group(int cn, char *name)
{
    int n, co, tmp, allow;

    if (name[0] == 0) {
        do_char_log(cn, 1, "Your group consists of:\n");
        do_char_log(cn, 1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", world.chars[cn].name,
                    (world.chars[cn].a_hp + 500) / 1000, world.chars[cn].hp[5], (world.chars[cn].a_end + 500) / 1000,
                    world.chars[cn].end[5], (world.chars[cn].a_mana + 500) / 1000, world.chars[cn].mana[5]);
        for (n = 1; n < 10; n++) {
            if ((co = world.chars[cn].data[n]) == 0) {
                continue;
            }
            if (isgroup(co, cn)) {
                do_char_log(cn, 1, "%-15.15s %d/%dH, %d/%dE, %d/%dM\n", world.chars[co].name,
                            (world.chars[co].a_hp + 500) / 1000, world.chars[co].hp[5],
                            (world.chars[co].a_end + 500) / 1000, world.chars[co].end[5],
                            (world.chars[co].a_mana + 500) / 1000, world.chars[co].mana[5]);
            } else {
                do_char_log(cn, 1, "%-15.15s (not acknowledged)\n", world.chars[co].name);
            }
        }
    } else {
        co = do_lookup_char(name);
        if (co == 0) {
            do_char_log(cn, 0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn) {
            do_char_log(cn, 0, "You're automatically part of your own group.\n");
            return;
        }
        if (!(world.chars[co].flags & (CF_PLAYER))) {
            do_char_log(cn, 0, "Sorry, %s is not a player.\n", name);
            return;
        }
        if (world.chars[co].used != USE_ACTIVE || (IS_INVISIBLE(co) && (invis_level(cn) < invis_level(co)))) {
            do_char_log(cn, 0, "Sorry, %s seems not to be online.\n", name);
            for (n = 1; n < 10; n++) {
                if (world.chars[cn].data[n] == co) {
                    do_char_log(cn, 0, "Inactive player removed from your group.\n");
                    world.chars[cn].data[n] = 0;
                }
            }
            return;
        }
        for (n = 1; n < 10; n++) {
            if (world.chars[cn].data[n] == co) {
                world.chars[cn].data[n] = 0;
                do_char_log(cn, 1, "%s removed from your group.\n", world.chars[co].name);
                do_char_log(co, 0, "You are no longer part of %s's group.\n", world.chars[cn].name);
                return;
            }
        }

        switch (max(points2rank(world.chars[cn].points_tot), points2rank(world.chars[co].points_tot))) {
        case 21:
            allow = 4;
            break;
        case 22:
            allow = 5;
            break;
        case 23:
            allow = 6;
            break;
        default:
            allow = 3;
            break;
        }

        if (abs(tmp = rankdiff(cn, co)) > allow) {
            do_char_log(cn, 0, "Sorry, you cannot group with %s; he is %d ranks %s you. Maximum distance is %d.\n",
                        world.chars[co].name, abs(tmp), tmp > 0 ? "above" : "below", allow);
            return;
        }

        for (n = 1; n < 10; n++) {
            if (world.chars[cn].data[n] == 0) {
                world.chars[cn].data[n] = co;
                do_char_log(cn, 1, "%s added to your group.\n", world.chars[co].name);
                do_char_log(co, 0, "You are now part of %s's group.\n", world.chars[cn].name);

                if (isgroup(co, cn)) {
                    do_char_log(cn, 1, "Two way group established.\n");
                    do_char_log(co, 1, "Two way group established.\n");
                } else {
                    do_char_log(co, 0, "Use \"#group %s\" to add her/him to your group.\n", world.chars[cn].name);
                }
                return;
            }
        }
        do_char_log(cn, 0, "Sorry, I can only handle ten group members.\n");
    }
}

void do_ignore(int cn, char *name, int flag)
{
    int n, co, tmp;

    if (!flag) {
        tmp = 30;
    } else {
        tmp = 50;
    }

    if (name[0] == 0) {
        do_char_log(cn, 1, "Your ignore group consists of:\n");
        for (n = tmp; n < tmp + 10; n++) {
            if ((co = world.chars[cn].data[n]) == 0) {
                continue;
            }
            do_char_log(cn, 1, "%15.15s\n", world.chars[co].name);
        }
    } else {
        co = do_lookup_char(name);
        if (co == 0) {
            do_char_log(cn, 0, "Sorry, I cannot find \"%s\".\n", name);
            return;
        }
        if (co == cn) {
            do_char_log(cn, 0, "Ignoring yourself won't do you much good.\n");
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (world.chars[cn].data[n] == co) {
                world.chars[cn].data[n] = 0;
                do_char_log(cn, 1, "%s removed from your ignore group.\n", world.chars[co].name);
                return;
            }
        }
        if (!(world.chars[co].flags & (CF_PLAYER))) {
            do_char_log(cn, 0, "Sorry, %s is not a player.\n", name);
            return;
        }
        for (n = tmp; n < tmp + 10; n++) {
            if (world.chars[cn].data[n] == 0) {
                world.chars[cn].data[n] = co;
                do_char_log(cn, 1, "%s added to your ignore group.\n", world.chars[co].name);
                return;
            }
        }
        do_char_log(cn, 0, "Sorry, I can only handle ten ignore group members.\n");
    }
}

void do_follow(int cn, char *name)
{
    int co;

    if (name[0] == 0) {
        if ((co = world.chars[cn].data[CHD_FOLLOWING]) != 0) {
            do_char_log(cn, 1, "You're following %s; type '#follow self' to stop.\n", world.chars[co].name);
        } else {
            do_char_log(cn, 1, "You're not following anyone.\n");
        }
        return;
    }
    co = do_lookup_char_self(name, cn);
    if (!co) {
        do_char_log(cn, 0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    if (co == cn) {
        do_char_log(cn, 1, "Now following no one.\n");
        world.chars[cn].data[CHD_FOLLOWING] = 0;
        world.chars[cn].goto_x = 0;
        return;
    }
    /* CS, 991127: No #FOLLOW of invisible Imps */
    if (world.chars[co].flags & (CF_INVISIBLE | CF_NOWHO) && invis_level(co) > invis_level(cn)) {
        do_char_log(cn, 0, "Sorry, I cannot find %s.\n", name);
        return;
    }
    world.chars[cn].data[CHD_FOLLOWING] = co;
    do_char_log(cn, 1, "Now following %s.\n", world.chars[co].name);
}

void do_fightback(int cn)
{
    if (world.chars[cn].data[CHD_FIGHTBACK]) {
        world.chars[cn].data[CHD_FIGHTBACK] = 0;
        do_char_log(cn, 1, "Auto-Fightback enabled.\n");
    } else {
        world.chars[cn].data[CHD_FIGHTBACK] = 1;
        do_char_log(cn, 1, "Auto-Fightback disabled.\n");
    }
}

void do_deposit(int cn, int g, int s)
{
    int m, v;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        do_char_log(cn, 0, "Sorry, deposit works only in banks.\n");
        return;
    }
    v = 100 * g + s;
    // DB: very large numbers map to negative signed integers - so this might be confusing as well
    if (v < 0) {
        do_char_log(cn, 0, "If you want to withdraw money, then say so!\n");
        return;
    }
    if (v > world.chars[cn].gold) {
        do_char_log(cn, 0, "Sorry, you don't have that much money.\n");
        return;
    }
    world.chars[cn].gold -= v;
    world.chars[cn].data[CHD_BANK] += v;

    do_update_char(cn);

    do_char_log(cn, 1, "You deposited %dG %dS; your new balance is %dG %dS.\n", v / 100, v % 100,
                world.chars[cn].data[CHD_BANK] / 100, world.chars[cn].data[CHD_BANK] % 100);
}

void do_withdraw(int cn, int g, int s)
{
    int m, v;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        do_char_log(cn, 0, "Sorry, withdraw works only in banks.\n");
        return;
    }
    v = 100 * g + s;

    if (v < 0) {
        do_char_log(cn, 0, "If you want to deposit money, then say so!\n");
        return;
    }
    if (v > world.chars[cn].data[CHD_BANK] || v < 0) {
        do_char_log(cn, 0, "Sorry, you don't have that much money in the bank.\n");
        return;
    }
    world.chars[cn].gold += v;
    world.chars[cn].data[CHD_BANK] -= v;

    do_update_char(cn);

    do_char_log(cn, 1, "You withdraw %dG %dS; your new balance is %dG %dS.\n", v / 100, v % 100,
                world.chars[cn].data[CHD_BANK] / 100, world.chars[cn].data[CHD_BANK] % 100);
}

int get_depot_cost(int cn)
{
    int n, in, tmp = 0;

    for (n = 0; n < 62; n++) {
        if ((in = world.chars[cn].depot[n]) != 0) {
            tmp += do_depot_cost(in);
        }
    }

    return tmp;
}

void do_balance(int cn)
{
    int m, tmp;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (!(world.map[m].flags & MF_BANK)) {
        do_char_log(cn, 0, "Sorry, balance works only in banks.\n");
        return;
    }
    do_char_log(cn, 1, "Your balance is %dG %dS.\n", world.chars[cn].data[CHD_BANK] / 100,
                world.chars[cn].data[CHD_BANK] % 100);

    tmp = get_depot_cost(cn);

    if (tmp) {
        do_char_log(cn, 1, "The rent for your depot is %dG %dS per Astonian day or %dG %dS per Earth day.\n", tmp / 100,
                    tmp % 100, (tmp * 18) / 100, (tmp * 18) % 100);
    }

    if (world.chars[cn].depot_sold) {
        do_char_log(cn, 1, "The bank sold %d items from your depot to cover the costs.\n", world.chars[cn].depot_sold);
        world.chars[cn].depot_sold = 0;
    }

    if (world.chars[cn].depot_cost) {
        do_char_log(cn, 1, "%dG %dS were deducted from your bank account as rent for your depot.\n",
                    world.chars[cn].depot_cost / 100, world.chars[cn].depot_cost % 100);
        world.chars[cn].depot_cost = 0;
    }
}

static const char *order = NULL;

int qsort_proc(const void *a, const void *b)
{
    int in, in2;
    const char *o;

    in = *((int *)a);
    in2 = *((int *)b);

    if (!in && !in2) {
        return 0;
    }

    if (in && !in2) {
        return -1;
    }
    if (!in && in2) {
        return 1;
    }

    for (o = order; *o; o++) {
        switch (*o) {
        case 'w':
            if ((world.items[in].flags & IF_WEAPON) && !(world.items[in2].flags & IF_WEAPON)) {
                return -1;
            }
            if (!(world.items[in].flags & IF_WEAPON) && (world.items[in2].flags & IF_WEAPON)) {
                return 1;
            }
            break;

        case 'a':
            if ((world.items[in].flags & IF_ARMOR) && !(world.items[in2].flags & IF_ARMOR)) {
                return -1;
            }
            if (!(world.items[in].flags & IF_ARMOR) && (world.items[in2].flags & IF_ARMOR)) {
                return 1;
            }
            break;

        case 'p':
            if ((world.items[in].flags & IF_USEDESTROY) && !(world.items[in2].flags & IF_USEDESTROY)) {
                return -1;
            }
            if (!(world.items[in].flags & IF_USEDESTROY) && (world.items[in2].flags & IF_USEDESTROY)) {
                return 1;
            }
            break;

        case 'h':
            if (world.items[in].hp[0] > world.items[in2].hp[0]) {
                return -1;
            }
            if (world.items[in].hp[0] < world.items[in2].hp[0]) {
                return 1;
            }
            break;

        case 'e':
            if (world.items[in].end[0] > world.items[in2].end[0]) {
                return -1;
            }
            if (world.items[in].end[0] < world.items[in2].end[0]) {
                return 1;
            }
            break;

        case 'm':
            if (world.items[in].mana[0] > world.items[in2].mana[0]) {
                return -1;
            }
            if (world.items[in].mana[0] < world.items[in2].mana[0]) {
                return 1;
            }
            break;

        case 'v':
            if (world.items[in].value > world.items[in2].value) {
                return -1;
            }
            if (world.items[in].value < world.items[in2].value) {
                return 1;
            }
            break;

        default:
            break;
        }
    }

    // fall back to sort by value
    if (world.items[in].value > world.items[in2].value) {
        return -1;
    }
    if (world.items[in].value < world.items[in2].value) {
        return 1;
    }

    if (world.items[in].temp > world.items[in2].temp) {
        return 1;
    }
    if (world.items[in].temp < world.items[in2].temp) {
        return -1;
    }

    return 0;
}

void do_sort(int cn, const char *arg)
{
    if (IS_BUILDING(cn)) {
        do_char_log(cn, 1, "Not in build-mode, dude.");
        return;
    }

    order = arg;

    qsort(world.chars[cn].item, 40, sizeof(int), qsort_proc);

    do_update_char(cn);
}

void do_depot(int cn)
{
    do_char_log(
            cn, 1,
            "This is your bank depot. You can store up to 62 items here. But you have to pay a rent for each item.\n");
    do_look_depot(cn, cn);
}

void do_lag(int cn, int lag)
{
    if (lag == 0) {
        do_char_log(cn, 1, "Lag control turned off (was at %d).\n", world.chars[cn].data[CHD_LAG] / TICKS);
        world.chars[cn].data[CHD_LAG] = 0;
        return;
    }
    if (lag > 20 || lag < 3) {
        do_char_log(cn, 1, "Lag control needs a value between 3 and 20. Use 0 to turn it off.\n");
        return;
    }
    world.chars[cn].data[CHD_LAG] = lag * TICKS;
    do_char_log(cn, 1, "Lag control will turn you to stone if lag exceeds %d seconds.\n", lag);
}

void do_god_give(int cn, int co)
{
    int in;

    in = world.chars[cn].citem;

    if (!in) {
        do_char_log(cn, 0, "You have nothing under your mouse cursor!\n");
        return;
    }

    if (!god_give_char(in, co)) {
        do_char_log(cn, 1, "god_give_char() returned error.\n");
        return;
    }
    do_char_log(cn, 1, "%s given to %s.\n", world.items[in].name, world.chars[co].name);
    chlog(cn, "IMP: Gave %s (t=%d) to %s (%d)", world.items[in].name, in, world.chars[co].name, co);
    world.chars[cn].citem = 0;
}

void do_gold(int cn, int val)
{
    if (world.chars[cn].citem) {
        do_char_log(cn, 0, "Please remove the item from your mouse cursor first.\n");
        return;
    }
    if (val < 1) {
        do_char_log(cn, 0, "That's not very much, is it?\n");
        return;
    }
    val *= 100;
    if (val > world.chars[cn].gold || val < 0) {
        do_char_log(cn, 0, "You don't have that much gold!\n");
        return;
    }

    world.chars[cn].gold -= val;
    world.chars[cn].citem = 0x80000000 | val;

    do_update_char(cn);

    do_char_log(cn, 1, "You take %dG from your purse.\n", val / 100);
}

void do_emote(int cn, char *text)
{
    if (!text) {
        return;
    }

    if (strchr(text, '%')) {
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You feel guilty.\n");
        chlog(cn, "emote: feels guilty (%s)", text);
    } else if (world.chars[cn].flags & CF_INVISIBLE) // JC: 091200: added anonymous emote
    {
        do_area_log(0, 0, world.chars[cn].x, world.chars[cn].y, 2, "Somebody %s.\n", text);
        chlog(cn, "emote(inv): %s", text);

    } else {
        do_area_log(0, 0, world.chars[cn].x, world.chars[cn].y, 2, "%s %s.\n", world.chars[cn].name, text);
        chlog(cn, "emote: %s", text);
    }
}

/*	added by SoulHunter 01.05.2000	*/
void do_create_note(int cn, char *text)
{
    int m, tmp = 132; // empty parchment template = 132

    if (!text) {
        return; // we wont create 'note' if we havent any text
    }
    if (strlen(text) >= 199) {
        return; // we wont create it if text is larger
    }
    // than size of description (200)

    chlog(cn, "created note: %s.", text);

    for (m = 0; m < 40; m++) // looking for free space in inventory
    {
        if (world.chars[cn].item[m] == 0) {
            tmp = god_create_item(tmp); // creating from template 132
            if (tmp)                    // successful
            {
                world.items[tmp].temp = 0;                      // clear template
                strcpy(&world.items[tmp].description[0], text); // copy new description
                world.items[tmp].flags |= IF_NOEXPIRE;
                world.items[tmp].carried = cn; // carried by <cn>
                world.chars[cn].item[m] = tmp; // item is in inventory
            }

            do_update_char(cn);
            return;
        }
    }
    // failed to find free space
    do_char_log(cn, 0, "You failed to create a note. Inventory is full!\n");
    return;
}
/* --SH end */

int dbatoi_self(int cn, const char *text)
{
    if (!text) {
        return cn;
    }
    if (!*text) {
        return cn; // no text means self - easier to do here
    }
    if (isdigit(*text)) {
        return atoi(text);
    } else {
        return do_lookup_char_self(text, cn);
    }
}

int dbatoi(const char *text)
{
    if (!text) {
        return 0;
    }
    if (isdigit(*text)) {
        return atoi(text);
    } else {
        return do_lookup_char(text);
    }
}

void do_become_purple(int cn)
{
    if (world.globals->ticker - world.chars[cn].data[CHD_PURPLEASKED] < TICKS * 60 &&
        !(world.chars[cn].kindred & KIN_PURPLE)) {
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 0, "You feel a god leave you. You feel alone. Scared. Unprotected.\n");
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 0,
                    "Another presence enters your mind. You feel hate. Lust. Rage. A Purple Cloud engulfs you.\n");
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 0, "\"THE GOD OF THE PURPLE WELCOMES YOU, MORTAL! MAY YOU BE A GOOD SLAVE!\"\n");
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 2, "Player killing flag set. May you enjoy the killing.\n");
        do_char_log(cn, 0, " \n");
        world.chars[cn].kindred |= KIN_PURPLE;
        world.chars[cn].temple_x = 558;
        world.chars[cn].temple_y = 542;

        do_update_char(cn);

        chlog(cn, "Converted to purple.");

        fx_add_effect(FX_EVILMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    } else {
        do_char_log(cn, 0, "Hmm. Nothing happened.\n");
    }
}

void do_stat(int cn)
{
    do_char_log(cn, 2, "items: %d/%d\n", world.globals->item_cnt, MAXITEM);
    do_char_log(cn, 2, "chars: %d/%d\n", world.globals->character_cnt, MAXCHARS);
    do_char_log(cn, 2, "effes: %d/%d\n", world.globals->effect_cnt, MAXEFFECT);

    do_char_log(cn, 2, "newmoon=%d\n", world.globals->newmoon);
    do_char_log(cn, 2, "fullmoon=%d\n", world.globals->fullmoon);
    do_char_log(cn, 2, "mdday=%d (%%28=%d)\n", world.globals->mdday, world.globals->mdday % 28);

    do_char_log(cn, 2, "mayhem=%s, looting=%s, close=%s, cap=%s, speedy=%s\n",
                world.globals->flags & GF_MAYHEM ? "yes" : "no", world.globals->flags & GF_LOOTING ? "yes" : "no",
                world.globals->flags & GF_CLOSEENEMY ? "yes" : "no", world.globals->flags & GF_CAP ? "yes" : "no",
                world.globals->flags & GF_SPEEDY ? "yes" : "no");
}

void do_enter(int cn)
{
    world.chars[cn].flags &= ~(CF_NOWHO | CF_INVISIBLE);
    do_announce(cn, 0, "%s entered the game.\n", world.chars[cn].name);
}

void do_leave(int cn)
{
    do_announce(cn, 0, "%s left the game.\n", world.chars[cn].name);
    world.chars[cn].flags |= (CF_NOWHO | CF_INVISIBLE);
}

void do_npclist(int cn, char *name)
{
    int n, foundalive = 0, foundtemp = 0;

    if (!name) {
        do_char_log(cn, 0, "Gimme a name to work with, dude!\n");
        return;
    }
    if (strlen(name) < 3 || strlen(name) > 35) {
        do_char_log(cn, 0, "What kind of name is that, dude?\n");
        return;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (!world.chars[n].used) {
            continue;
        }
        if (world.chars[n].flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(world.chars[n].name, name)) {
            continue;
        }

        foundalive++;

        do_char_log(cn, 1, "C%4d %-20.20s %.20s\n", n, world.chars[n].name, world.chars[n].description);
    }
    for (n = 1; n < MAXTCHARS; n++) {
        if (!world.char_templates[n].used) {
            continue;
        }
        if (world.char_templates[n].flags & CF_PLAYER) {
            continue;
        }
        if (!strstr(world.char_templates[n].name, name)) {
            continue;
        }

        foundtemp++;

        do_char_log(cn, 1, "T%4d %-20.20s %.20s\n", n, world.char_templates[n].name,
                    world.char_templates[n].description);
    }

    if (foundalive || foundtemp) {
        do_char_log(cn, 1, " \n");
    }
    do_char_log(cn, 1, "%d characters, %d templates by that name\n", foundalive, foundtemp);
}

void do_respawn(int cn, int co)
{
    if (co < 1 || co >= MAXTCHARS) {
        do_char_log(cn, 0, "That template number is a bit strange, don't you think so, dude?\n");
        return;
    }
    world.globals->reset_char = co;
}

void do_list_net(int cn, int co)
{
    int n;

    do_char_log(cn, 1, "%s is know to log on from the following addresses:\n", world.chars[co].name);

    for (n = 80; n < 90; n++) {
        do_char_log(cn, 1, "%d.%d.%d.%d\n", world.chars[co].data[n] & 255, (world.chars[co].data[n] >> 8) & 255,
                    (world.chars[co].data[n] >> 16) & 255, (world.chars[co].data[n] >> 24) & 255);
    }
}

void do_list_all_flagged(int cn, unsigned long long flag)
{
    int n;

    for (n = 1; n < MAXCHARS; n++) {
        if (!world.chars[n].used || !IS_PLAYER(n) || !(world.chars[n].flags & flag)) {
            continue;
        }
        do_char_log(cn, 1, "%04d %s\n", n, world.chars[n].name);
    }
}

void do_make_soulstone(int cn, int cexp)
{
    int in, rank;

    in = god_create_item(IT_SOULSTONE);
    if (in) {
        rank = points2rank(cexp);

        sprintf(world.items[in].name, "Soulstone");
        sprintf(world.items[in].reference, "soulstone");
        sprintf(world.items[in].description, "Level %d soulstone, holding %d exp.", rank, cexp);

        world.items[in].data[IDD_SOUL_RANK] = rank;
        world.items[in].data[IDD_SOUL_EXP] = cexp;
        world.items[in].temp = 0;
        world.items[in].driver = IDR_SOULSTONE;

        god_give_char(in, cn);
    }
}

void do_become_skua(int cn)
{
    int days;

    if (!(world.chars[cn].kindred & KIN_PURPLE)) {
        do_char_log(cn, 0, "Hmm. Nothing happened.\n");
        return;
    } else {
        days = (world.globals->ticker - world.chars[cn].data[CHD_ATTACKTIME]) / (60 * TICKS) / 60 / 24;
        if (days < 30) {
            do_char_log(cn, 0, "You have %u days of penance left.\n", 30 - days);
            return;
        }

        do_char_log(cn, 0, " \n");
        do_char_log(cn, 0,
                    "You feel the presence of a god again. You feel protected.  Your desire to kill subsides.\n");
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 0, "\"THE GOD SKUA WELCOMES YOU, MORTAL! YOUR BONDS OF SLAVERY ARE BROKEN!\"\n");
        do_char_log(cn, 0, " \n");
        do_char_log(cn, 2, "Player killing flag cleared.\n");
        do_char_log(cn, 0, " \n");

        world.chars[cn].kindred &= ~KIN_PURPLE;
        world.chars[cn].data[CHD_ATTACKTIME] = 0;
        world.chars[cn].data[CHD_ATTACKVICT] = 0;
        world.chars[cn].temple_x = 512;
        world.chars[cn].temple_y = 512;
        chlog(cn, "Converted to skua. (%u days elapsed)", days);
        fx_add_effect(FX_EVILMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
    }
}

void do_command(int cn, char *ptr)
{
    int n, m;
    int f_c, f_g, f_i, f_s, f_p, f_m, f_u, f_sh, f_gi, f_giu, f_gius, f_pol, f_gg;
    char arg[10][40], *args[10];
    char *cmd;

    for (n = 0; n < 10; n++) {
        args[n] = NULL;
        arg[n][0] = 0;
    }

    for (n = 0; n < 10; n++) {
        m = 0;
        if (*ptr == '\"') {
            ptr++;
            while (*ptr && *ptr != '\"' && m < 39) {
                arg[n][m++] = *ptr++;
            }
            if (*ptr == '"') {
                ptr++;
            }
        } else {
            while (isalnum(*ptr) && m < 39) {
                arg[n][m++] = *ptr++;
            }
        }
        arg[n][m] = 0;
        while (isspace(*ptr)) {
            ptr++;
        }
        if (!*ptr) {
            break;
        }
        args[n] = ptr;
    }

    cmd = arg[0];
    strlower(cmd);

    f_gg = (world.chars[cn].flags & CF_GREATERGOD) != 0; // greater god
    f_c = (world.chars[cn].flags & CF_CREATOR) != 0;     // creator
    f_g = (world.chars[cn].flags & CF_GOD) != 0;         // god
    f_i = (world.chars[cn].flags & CF_IMP) != 0;         // imp
    f_s = (world.chars[cn].flags & CF_STAFF) != 0;       // staff
    f_p = (world.chars[cn].flags & CF_PLAYER) != 0;      // player
    f_u = (world.chars[cn].flags & CF_USURP) != 0;       // usurp
    f_m = !f_p;                                          // mob
    f_sh = (world.chars[cn].flags & CF_SHUTUP) != 0;     // shutup
    f_gi = f_g || f_i;
    f_giu = f_gi || f_u;
    f_gius = f_giu || f_s;
    f_pol = (world.chars[cn].flags & (CF_POH_LEADER | CF_GOD)) != 0;

    switch (cmd[0]) {
    case 'a':
        if (prefix(cmd, "afk") && f_p) {
            do_afk(cn, args[0]);
            return;
        };
        if (prefix(cmd, "allow") && f_p) {
            do_allow(cn, dbatoi(arg[1]));
            return;
        };
        if (prefix(cmd, "announce") && f_gius) {
            do_announce(cn, cn, "%s\n", args[0]);
            return;
        }
        if (prefix(cmd, "addban") && f_gi) {
            god_add_ban(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'b':
        if (prefix(cmd, "bow") && !f_sh) /*!*/
        {
            world.chars[cn].misc_action = DR_BOW;
            return;
        };
        if (prefix(cmd, "balance") && !f_m) {
            do_balance(cn);
            return;
        }
        if (prefix(cmd, "black") && f_g) {
            god_set_flag(cn, dbatoi(arg[1]), CF_BLACK);
            return;
        }
        if (prefix(cmd, "build") && f_c) {
            god_build(cn, atoi(arg[1]));
            return;
        }
        break;
    case 'c':
        if (prefix(cmd, "cap") && f_g) {
            set_cap(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "caution") && f_gius) {
            do_caution(cn, cn, "%s\n", args[0]);
            return;
        }
        if (prefix(cmd, "ccp") && f_i) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_CCP);
            return;
        };
        if (prefix(cmd, "closenemey") && f_g) {
            god_set_gflag(cn, GF_CLOSEENEMY);
            return;
        };
        if (prefix(cmd, "create") && f_g) {
            god_create(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "creator") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_CREATOR);
            return;
        };
        break;
    case 'd':
        if (prefix(cmd, "deposit") && !f_m) {
            do_deposit(cn, atoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "depot") && !f_m) {
            do_depot(cn);
            return;
        };
        if (prefix(cmd, "delban") && f_giu) {
            god_del_ban(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "diffi") && f_g) {
            game().builder.set_level(atoi(arg[1]));
            return;
        }
        break;
    case 'e':
        if (prefix(cmd, "effect") && f_g) {
            effectlist(cn);
            return;
        }
        if (prefix(cmd, "emote")) {
            do_emote(cn, args[0]);
            return;
        }
        if (prefix(cmd, "enemy") && f_giu) {
            do_enemy(cn, arg[1], arg[2]);
            return;
        }
        if (prefix(cmd, "enter") && f_gi) {
            do_enter(cn);
            return;
        }
        if (prefix(cmd, "exit") && f_u) {
            god_exit_usurp(cn);
            return;
        };
        if (prefix(cmd, "eras") && f_g) /*!*/
        {
            break;
        };
        if (prefix(cmd, "erase") && f_g) /*!*/
        {
            god_erase(cn, dbatoi(arg[1]), 0);
            return;
        };
        break;
    case 'f':
        if (prefix(cmd, "fightback")) {
            do_fightback(cn);
            return;
        }
        if (prefix(cmd, "follow") && !f_m) {
            do_follow(cn, arg[1]);
            return;
        }
        if (prefix(cmd, "force") && f_giu) {
            god_force(cn, arg[1], args[1]);
            return;
        }
        break;
    case 'g':
        if (prefix(cmd, "gtell") && !f_m) /*!*/
        {
            do_gtell(cn, args[0]);
            return;
        }
        if (prefix(cmd, "gold")) {
            do_gold(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "golden") && f_g) {
            god_set_flag(cn, dbatoi(arg[1]), CF_GOLDEN);
            return;
        }
        if (prefix(cmd, "group") && !f_m) {
            do_group(cn, arg[1]);
            return;
        }
        if (prefix(cmd, "gargoyle") && f_gi) {
            god_gargoyle(cn);
            return;
        }
        if (prefix(cmd, "ggold") && f_g) {
            god_gold_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]), arg[3]);
            return;
        }
        if (prefix(cmd, "give") && f_giu) {
            do_god_give(cn, dbatoi(arg[1]));
            return;
        }
        if (prefix(cmd, "goto") && f_giu) /*!*/
        {
            god_goto(cn, cn, arg[1], arg[2]);
            return;
        }
        if (prefix(cmd, "god") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GOD);
            return;
        }
        if (prefix(cmd, "greatergod") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GREATERGOD);
            return;
        }
        if (prefix(cmd, "greaterinv") && f_gg) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_GREATERINV);
            return;
        }
        if (prefix(cmd, "grolm") && f_gi) {
            god_grolm(cn);
            return;
        }
        if (prefix(cmd, "grolminfo") && f_gi) {
            god_grolm_info(cn);
            return;
        }
        if (prefix(cmd, "grolmstart") && f_g) {
            god_grolm_start(cn);
            return;
        }
        break;
    case 'h':
        if (prefix(cmd, "help")) {
            do_help(cn, arg[1]);
            return;
        }
        break;
    case 'i':
        if (prefix(cmd, "ignore") && !f_m) {
            do_ignore(cn, arg[1], 0);
            return;
        }
        if (prefix(cmd, "iignore") && !f_m) {
            do_ignore(cn, arg[1], 1);
            return;
        }
        if (prefix(cmd, "iinfo") && f_g) {
            god_iinfo(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "immortal") && f_u) {
            god_set_flag(cn, cn, CF_IMMORTAL);
            return;
        }
        if (prefix(cmd, "immortal") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_IMMORTAL);
            return;
        }
        if (prefix(cmd, "imp") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_IMP);
            return;
        }
        if (prefix(cmd, "info") && f_gius) {
            god_info(cn, dbatoi_self(cn, arg[1]));
            return;
        }
        if (prefix(cmd, "init") && f_g) {
            game().names.load_names();
            game().names.load_words();
            do_char_log(cn, 1, "Done.\n");
            return;
        }
        if (prefix(cmd, "infrared") && f_giu) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_INFRARED);
            return;
        }
        if (prefix(cmd, "invisible") && f_giu) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_INVISIBLE);
            return;
        }
        if (prefix(cmd, "ipshow") && f_giu) {
            do_list_net(cn, dbatoi(arg[1]));
            return;
        }
        if (prefix(cmd, "itell") && f_giu) {
            do_itell(cn, args[0]);
            return;
        }
        break;
    case 'k':
        if (prefix(cmd, "kick") && f_giu) {
            god_kick(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'l':
        if (prefix(cmd, "lag") && !f_m) {
            do_lag(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "leave") && f_gi) {
            do_leave(cn);
            return;
        }
        if (prefix(cmd, "light") && f_c) {
            init_lights();
            return;
        };
        if (prefix(cmd, "look") && f_gius) {
            do_look_char(cn, dbatoi_self(cn, arg[1]), 1, 0, 0);
            return;
        };
        if (prefix(cmd, "lookdepot") && f_gg) {
            do_look_player_depot(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "lookinv") && f_gg) {
            do_look_player_inventory(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "lookequip") && f_gg) {
            do_look_player_equipment(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "looting") && f_g) {
            god_set_gflag(cn, GF_LOOTING);
            return;
        };
        if (prefix(cmd, "lower") && f_g) {
            god_lower_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "luck") && f_giu) {
            god_luck(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "listban") && f_giu) {
            god_list_ban(cn);
            return;
        };
        if (prefix(cmd, "listimps") && f_giu) {
            god_implist(cn);
            return;
        };
        if (prefix(cmd, "listgolden") && f_giu) {
            do_list_all_flagged(cn, CF_GOLDEN);
            return;
        };
        if (prefix(cmd, "listblack") && f_giu) {
            do_list_all_flagged(cn, CF_BLACK);
            return;
        };
        break;
    case 'm':
        if (prefix(cmd, "mayhem") && f_g) {
            god_set_gflag(cn, GF_MAYHEM);
            return;
        };
        if (prefix(cmd, "mark") && f_giu) {
            do_mark(cn, dbatoi(arg[1]), args[1]);
            return;
        };
        if (prefix(cmd, "me")) {
            do_emote(cn, args[0]);
            return;
        };
        if (prefix(cmd, "mirror") && f_giu) {
            god_mirror(cn, arg[1], arg[2]);
            return;
        };
        break;
    case 'n':
        if (prefix(cmd, "noshout") && !f_m) {
            do_noshout(cn);
            return;
        };
        if (prefix(cmd, "nostaff") && f_giu) {
            do_nostaff(cn);
            return;
        };
        if (prefix(cmd, "notell") && !f_m) {
            do_notell(cn);
            return;
        };
        if (prefix(cmd, "name") && f_giu) {
            god_set_name(cn, dbatoi(arg[1]), args[1]);
            return;
        };
        if (prefix(cmd, "nodesc") && f_giu) {
            god_reset_description(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "nolist") && f_gi) {
            god_set_flag(cn, dbatoi(arg[1]), CF_NOLIST);
            return;
        };
        if (prefix(cmd, "noluck") && f_giu) {
            god_luck(cn, dbatoi_self(cn, arg[1]), -atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "nowho") && f_gi) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_NOWHO);
            return;
        };
        if (prefix(cmd, "npclist") && f_giu) {
            do_npclist(cn, args[0]);
            return;
        };
        break;
    case 'p':
        if (prefix(cmd, "passwor") && f_g) {
            break;
        };
        if (prefix(cmd, "password") && f_g) {
            god_change_pass(cn, dbatoi(arg[1]), arg[2]);
            return;
        };
        if (prefix(cmd, "password")) {
            god_change_pass(cn, cn, arg[1]);
            return;
        };
        if (prefix(cmd, "poh") && f_pol) {
            god_set_flag(cn, dbatoi(arg[1]), CF_POH);
            return;
        };
        if (prefix(cmd, "pol") && f_pol) {
            god_set_flag(cn, dbatoi(arg[1]), CF_POH_LEADER);
            return;
        };
        if (prefix(cmd, "prof") && f_g) {
            god_set_flag(cn, cn, CF_PROF);
            return;
        };
        if (prefix(cmd, "purple") && f_g) {
            god_set_purple(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "purpl") && !f_g) {
            break;
        };
        if (prefix(cmd, "purple") && !f_m && !f_g) {
            do_become_purple(cn);
            return;
        };
        if (prefix(cmd, "peras") && f_g) {
            break;
        };
        if (prefix(cmd, "perase") && f_g) {
            god_erase(cn, dbatoi(arg[1]), 1);
            return;
        };
        if (prefix(cmd, "pktcnt") && f_g) {
            game().packet_stats.log();
            return;
        };
        if (prefix(cmd, "pktcl") && f_g) {
            game().command_stats.log();
            return;
        };
        break;
    case 'r':
        if (prefix(cmd, "rac")) {
            break;
        };
        if (prefix(cmd, "rais")) {
            break;
        };
        if (prefix(cmd, "raise") && f_giu) {
            god_raise_char(cn, dbatoi_self(cn, arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "recall") && f_giu) {
            god_goto(cn, cn, "512", "512");
            return;
        };
        if (prefix(cmd, "respawn") && f_giu) {
            do_respawn(cn, atoi(arg[1]));
            return;
        };
        break;
    case 's':
        if (prefix(cmd, "s")) {
            break;
        };
        if (prefix(cmd, "shout")) {
            do_shout(cn, args[0]);
            return;
        };
        if (prefix(cmd, "safe") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_SAFE);
            return;
        };
        if (prefix(cmd, "save") && f_g) {
            god_save(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "seen")) {
            do_seen(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "send") && f_g) {
            god_goto(cn, dbatoi(arg[1]), arg[2], arg[3]);
            return;
        }
        if (prefix(cmd, "shutup") && f_gius) {
            god_shutup(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "skill") && f_g) {
            god_skill(cn, dbatoi_self(cn, arg[1]), skill_lookup(arg[2]), atoi(arg[3]));
            return;
        };
        if (prefix(cmd, "skua")) {
            do_become_skua(cn);
            return;
        };
        if (prefix(cmd, "slap") && f_giu) {
            god_slap(cn, dbatoi_self(cn, arg[1]));
            return;
        };
        if (prefix(cmd, "sort")) {
            do_sort(cn, arg[1]);
            return;
        };
        if (prefix(cmd, "soulstone") && f_g) {
            do_make_soulstone(cn, atoi(arg[1]));
            return;
        }
        if (prefix(cmd, "speedy") && f_g) {
            god_set_gflag(cn, GF_SPEEDY);
            return;
        };
        if (prefix(cmd, "spellignore") && !f_m) {
            do_spellignore(cn);
            return;
        };
        if (prefix(cmd, "sprite") && f_giu) {
            god_spritechange(cn, dbatoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "stell") && f_gius) {
            do_stell(cn, args[0]);
            return;
        };
        if (prefix(cmd, "stat") && f_g) {
            do_stat(cn);
            return;
        };
        if (prefix(cmd, "staff") && f_g) {
            god_set_flag(cn, dbatoi_self(cn, arg[1]), CF_STAFF);
            return;
        };
        if (prefix(cmd, "steal") && f_gg) {
            do_steal_player(cn, arg[1], arg[2]);
            return;
        };
        if (prefix(cmd, "summon") && f_g) {
            god_summon(cn, arg[1], arg[2], arg[3]);
            return;
        };
        break;
    case 't':
        if (prefix(cmd, "tell")) {
            do_tell(cn, arg[1], args[1]);
            return;
        };
        if (prefix(cmd, "tavern") && f_g && !f_m) {
            god_tavern(cn);
            return;
        };
        if (prefix(cmd, "temple") && f_giu) {
            god_goto(cn, cn, "800", "800");
            return;
        };
        if (prefix(cmd, "thrall") && f_giu) {
            god_thrall(cn, arg[1], arg[2]);
            return;
        };
        if (prefix(cmd, "time")) {
            show_time(cn);
            return;
        };
        if (prefix(cmd, "tinfo") && f_g) {
            god_tinfo(cn, atoi(arg[1]));
            return;
        };
        if (prefix(cmd, "top") && f_g) {
            god_top(cn);
            return;
        };
        break;
    case 'u':
        if (prefix(cmd, "u")) {
            break;
        };
        if (prefix(cmd, "unique") && f_g) {
            god_unique(cn);
            return;
        };
        if (prefix(cmd, "usurp") && f_giu) {
            god_usurp(cn, dbatoi(arg[1]));
            return;
        };
        break;
    case 'w':
        if (prefix(cmd, "who") && f_gius) {
            god_who(cn);
            return;
        };
        if (prefix(cmd, "who")) {
            user_who(cn);
            return;
        };
        if (prefix(cmd, "wave") && !f_sh) {
            world.chars[cn].misc_action = DR_WAVE;
            return;
        };
        if (prefix(cmd, "withdraw") && !f_m) {
            do_withdraw(cn, atoi(arg[1]), atoi(arg[2]));
            return;
        };
        if (prefix(cmd, "write") && f_giu) {
            do_create_note(cn, args[0]);
            return;
        };
        break;
    }
    do_char_log(cn, 0, "Unknown command #%s\n", cmd);
}

/* The creator password: a player who says it becomes a greater god.
   god_password_hash in server.conf holds its crypt() hash (yescrypt,
   SHA-512, ... or the original DES "k7..." form: crypt() takes the method
   and salt from the hash). Empty or unset: nobody can. */
static int is_god_password(const char *text)
{
    const char *hash = config_get("god_password_hash", "");
    const char *res;

    if (!*hash) {
        return 0;
    }
    res = crypt(text, hash);
    return res && res[0] != '*' && strcmp(res, hash) == 0;
}

void do_say(int cn, char *text)
{
    const char *ptr;
    int n, m, in;

    if (world.chars[cn].flags & CF_PLAYER) {
        player_analyser(cn, text);
    }

    if ((world.chars[cn].flags & CF_PLAYER) && *text != '|') {
        world.chars[cn].data[CHD_SAYCOUNT] += CNTSAY;
        if (world.chars[cn].data[CHD_SAYCOUNT] > MAXSAY) {
            do_char_log(cn, 0, "Oops, you're a bit too fast for me!\n");
            return;
        }
    }

    if (is_god_password(text)) {
        world.chars[cn].flags |= CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;
        do_char_log(cn, 0, "Yes, Sire, I recognise you!\n");
        do_area_log(cn, 0, world.chars[cn].x, world.chars[cn].y, 0, "openMerc RECOGNISES ITS CREATOR!\n");
        return;
    }

    if ((strcmp(text, "Skua!") == 0 && !(world.chars[cn].kindred & KIN_PURPLE)) ||
        (strcmp(text, "Purple!") == 0 && (world.chars[cn].kindred & KIN_PURPLE))) {
        if (world.chars[cn].luck > 100) {
            if (world.chars[cn].a_hp < world.chars[cn].hp[5] * 200) {
                world.chars[cn].a_hp += 50000 + RANDOM(100000);
                if (world.chars[cn].a_hp > world.chars[cn].hp[5] * 1000) {
                    world.chars[cn].a_hp = world.chars[cn].hp[5] * 1000;
                }
                world.chars[cn].luck -= 25;
            }
            if (world.chars[cn].a_end < world.chars[cn].end[5] * 200) {
                world.chars[cn].a_end += 50000 + RANDOM(100000);
                if (world.chars[cn].a_end > world.chars[cn].end[5] * 1000) {
                    world.chars[cn].a_end = world.chars[cn].end[5] * 1000;
                }
                world.chars[cn].luck -= 10;
            }
            if (world.chars[cn].a_mana < world.chars[cn].mana[5] * 200) {
                world.chars[cn].a_mana += 50000 + RANDOM(100000);
                if (world.chars[cn].a_mana > world.chars[cn].mana[5] * 1000) {
                    world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
                }
                world.chars[cn].luck -= 50;
            }
        }
    }

    if (strcmp(text, "help") == 0) {
        do_char_log(cn, 0, "Use #help instead.\n");
    }

    // direct log write from client
    if (*text == '|') {
        chlog(cn, "%s", text);
        return;
    }

    if (*text == '#' || *text == '/') {
        do_command(cn, text + 1);
        return;
    }

    ptr = text;

    if (world.chars[cn].flags & CF_SHUTUP) {
        do_char_log(cn, 0, "You try to say something, but you only produce a croaking sound.\n");
        return;
    }

    m = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[m].flags & MF_UWATER) {
        for (n = 0; n < 20; n++) {
            if ((in = world.chars[cn].spell[n]) != 0 && world.items[in].temp == IT_GREENPILL) {
                break; // blue pill
            }
        }
        if (n == 20) {
            ptr = "Blub!";
        }
    }

    for (n = m = 0; text[n]; n++) {
        if (m == 0 && isalpha(text[n])) {
            m++;
            continue;
        }
        if (m == 1 && isalpha(text[n])) {
            continue;
        }
        if (m == 1 && text[n] == ':') {
            m++;
            continue;
        }
        if (m == 2 && text[n] == ' ') {
            m++;
            continue;
        }
        if (m == 3 && text[n] == '"') {
            m++;
            break;
        }
        m = 0;
    }

    /* CS, 991113: Enable selective seeing of an invisible players' name */
    if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
        do_area_say1(cn, world.chars[cn].x, world.chars[cn].y, ptr);
    } else {
        do_area_log(0, 0, world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n", world.chars[cn].name, ptr);
    }

    if (m == 4) {
        god_slap(0, cn);
        chlog(cn, "Punished for trying to fake another character");
    }
    if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
        chlog(cn, "Says \"%s\" %s", text, ptr != text ? ptr : "");
    }

    /* support for riddles (lab 9) */
    (void)game().riddles.hear(Character(cn), text);
}

void process_options(int cn, char *buf)
{
    char *ptr = buf;
    int s = 0;

    if (*buf == '#') {
        ptr++;
        s = atoi(ptr);
        while (isdigit(*ptr)) {
            ptr++;
        }
        while (*ptr == '#') {
            ptr++;
        }

        memmove(buf, ptr, strlen(ptr) + 1);

        if (s) {
            do_area_sound(cn, 0, world.chars[cn].x, world.chars[cn].y, s);
        }
    }
}

void do_sayx(int cn, const char *format, ...)
{
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsprintf(buf, format, args);
    va_end(args);

    process_options(cn, buf);

    if (world.chars[cn].flags & (CF_PLAYER)) {
        do_area_log(0, 0, world.chars[cn].x, world.chars[cn].y, 3, "%.30s: \"%.300s\"\n", world.chars[cn].name, buf);
    } else {
        do_area_log(0, 0, world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n", world.chars[cn].name, buf);
    }
}

int do_char_score(int cn)
{
    return (int)(sqrt(world.chars[cn].points_tot)) / 7 + 7;
}

void remove_enemy(int co)
{
    int n, m;

    for (n = 1; n < MAXCHARS; n++) {
        for (m = 0; m < 4; m++) {
            if (world.chars[n].enemy[m] == co) {
                world.chars[n].enemy[m] = 0;
            }
        }
    }
}

// For examining a corpse for special stuff at a glance with Sense Magic.
// msg must be a do_char_log() format string like "you see %s in the corpse.\n".
void do_ransack_corpse(int cn, int co, const char *msg)
{
    int in, n;

    // Check for unique weapon in hand
    if ((in = world.chars[co].worn[WN_RHAND]) && is_unique(in) && world.chars[cn].skill[SK_SENSE][5] > RANDOM(200)) {
        do_char_log(cn, 0, msg, "a rare weapon");
    }
    // Check for items in inventory
    /* SH 30.06.00 */
    for (n = 0; n < 40; n++) {
        if (!(in = world.chars[co].item[n])) {
            continue;
        }
        if (!(world.items[in].flags & IF_MAGIC)) {
            continue; // this item havent 'magic' flag
        }
        if (is_unique(in) && world.chars[cn].skill[SK_SENSE][5] > RANDOM(200)) {
            do_char_log(cn, 0, msg, "a rare weapon");
            continue;
        }
        if (is_scroll(in) && world.chars[cn].skill[SK_SENSE][5] > RANDOM(200)) {
            do_char_log(cn, 0, msg, "a magical scroll");
            continue;
        }
        if (is_potion(in) && world.chars[cn].skill[SK_SENSE][5] > RANDOM(200)) {
            do_char_log(cn, 0, msg, "a magical potion");
            continue;
        }
        if ((world.items[in].placement & 0x00) && world.chars[cn].skill[SK_SENSE][5] > RANDOM(200)) {
            do_char_log(cn, 0, msg, " a magical belt");
            continue;
        }
    }
}

// note: cn may be zero!!
/* the sound a dying character makes: Grolms and Gargoyles (by what they
   look like: sprite sets 10 and 16) have their own cries, 17 and 18; the
   rest use their sound group's death cry (sound + 2). The original gave the
   species cries only to the pentagram/arena Grolms and Gargoyles (templates
   364-381); a data fix can't do it, as `sound` is the base of a whole
   group (spell +1, death +2, miss +3, hit +4, ...). */
int death_cry(int co)
{
    int sprite = world.chars[co].sprite;

    if (sprite >= 2000) {
        switch ((sprite - 2000) / 1024) {
        case 10:
            return 17; // Grolm
        case 16:
            return 18; // Gargoyle
        }
    }
    return world.chars[co].sound + 2;
}

void do_char_killed(int cn, int co)
{
    int n, in, m, tmp, wimp, cc = 0, fn, r1, r2;
    unsigned long long mf;

    do_notify_char(co, NT_DIED, cn, 0, 0, 0);

    if (cn) {
        chlog(cn, "Killed %s (%d)", world.chars[co].name, co);
    } else {
        chlog(co, "Died");
    }

    mf = world.map[world.chars[co].x + world.chars[co].y * MAPX].flags;
    if (cn) {
        mf &= world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags;
    }

    {
        int cry = death_cry(co);
        do_area_sound(co, 0, world.chars[co].x, world.chars[co].y, cry);
        char_play_sound(co, cry, -150, 0);
    }

    // cleanup for ghost companions
    if (world.chars[co].temp == CT_COMPANION) {
        cc = world.chars[co].data[CHD_MASTER];
        if (IS_SANECHAR(cc) && (world.chars[cc].data[CHD_COMPANION] == co)) {
            world.chars[cc].data[CHD_COMPANION] = 0;
        }
        world.chars[co].data[CHD_MASTER] = 0;
    }

    // a player killed someone or something.
    if (cn && cn != co && (world.chars[cn].flags & (CF_PLAYER)) && !(mf & MF_ARENA)) {
        world.chars[cn].alignment -= world.chars[co].alignment / 50;
        if (world.chars[cn].alignment > 7500) {
            world.chars[cn].alignment = 7500;
        }
        if (world.chars[cn].alignment < -7500) {
            world.chars[cn].alignment = -7500;
        }

        // becoming purple
        if (world.chars[co].temp == CT_PRIEST) // add all other priests of the purple one here...
        {
            if (world.chars[cn].kindred & KIN_PURPLE) {
                do_char_log(cn, 1, "Ahh, that felt good!\n");
            } else {
                world.chars[cn].data[CHD_PURPLEASKED] = world.globals->ticker;
                do_char_log(cn, 0, "So, you want to be a player killer, right?\n");
                do_char_log(cn, 0, "To join the purple one and be a killer, type #purple now.\n");
                fx_add_effect(FX_GOODMAGIC, 0, world.chars[cn].x, world.chars[cn].y, 0);
            }
        }

        if (!(world.chars[co].flags & (CF_PLAYER)) && world.chars[co].alignment == 10000) // shopkeepers & questgivers
        {
            do_char_log(cn, 0, "You feel a god look into your soul. He seems to be angry.\n");

            world.chars[cn].data[CHD_SHOPKILLS]++;
            if (world.chars[cn].data[CHD_SHOPKILLS] < 50) {
                tmp = -world.chars[cn].data[CHD_SHOPKILLS] * 100;
            } else {
                tmp = -5000;
            }
            world.chars[cn].luck += tmp;
            chlog(cn, "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, world.chars[cn].luck,
                  world.chars[co].name, co, world.chars[co].temp);
        }

        // update statistics
        r1 = points2rank(world.chars[cn].points_tot);
        r2 = points2rank(world.chars[co].points_tot);

        if (abs(r1 - r2) < 3) // aprox. own rank
        {
            world.chars[cn].data[CHD_KILLS_AT]++; // overall counter
            if (world.chars[co].data[CHD_GROUP] == 27) {
                world.chars[cn].data[CHD_BSKILLS_AT]++; // black stronghold counter
            }
        } else if (r2 > r1) // above own rank
        {
            world.chars[cn].data[CHD_KILLS_ABOVE]++;
            if (world.chars[co].data[CHD_GROUP] == 27) {
                world.chars[cn].data[CHD_BSKILLS_ABOVE]++;
            }
        } else // below own rank
        {
            world.chars[cn].data[CHD_KILLS_BELOW]++;
            if (world.chars[co].data[CHD_GROUP] == 27) {
                world.chars[cn].data[CHD_BSKILLS_BELOW]++;
            }
        }

        if (world.chars[co].flags & (CF_PLAYER)) {
            world.chars[cn].data[CHD_PLAYERKILLS]++;
        } else {
            if (world.chars[co].monster_class && !killed_class(cn, world.chars[co].monster_class)) {
                do_char_log(cn, 0, "You just killed your first %s. Good job.\n",
                            get_class_name(world.chars[co].monster_class));
                do_give_exp(cn, do_char_score(co) * 25, 0, -1);
            }
        }
    }

    // a follower (garg, ghost comp or whatever) killed someone or something.
    if (cn && cn != co && !(world.chars[cn].flags & (CF_PLAYER)) && (cc = world.chars[cn].data[CHD_MASTER]) != 0 &&
        (world.chars[cc].flags & (CF_PLAYER))) {
        if (!(world.chars[co].flags & (CF_PLAYER)) && world.chars[co].alignment == 10000) {
            do_char_log(cc, 0,
                        "A goddess is about to turn your follower into a frog, but notices that you are responsible. "
                        "You feel her do something to you. Nothing good, that's for sure.\n");

            world.chars[cc].data[CHD_SHOPKILLS]++;
            if (world.chars[cc].data[CHD_SHOPKILLS] < 50) {
                tmp = -world.chars[cc].data[CHD_SHOPKILLS] * 100;
            } else {
                tmp = -5000;
            }
            world.chars[cc].luck += tmp;
            chlog(cc, "Reduced luck by %d to %d for killing %s (%d, t=%d)", tmp, world.chars[cn].luck,
                  world.chars[co].name, co, world.chars[co].temp);
        }
        do_area_notify(cc, co, world.chars[cc].x, world.chars[cc].y, NT_SEEHIT, cc, co, 0, 0);
    }

    if (world.chars[co].flags & (CF_PLAYER)) {
        if (world.chars[co].luck < 0) {
            world.chars[co].luck = min(0, world.chars[co].luck + 10);
        }

        // set killed by message (buggy!)
        world.chars[co].data[CHD_DEATHS]++;
        if (cn) {
            if (world.chars[cn].flags & (CF_PLAYER)) {
                world.chars[co].data[CHD_KILLEDBY] = cn | 0x10000;
            } else {
                world.chars[co].data[CHD_KILLEDBY] = world.chars[cn].temp;
            }
        } else {
            world.chars[co].data[CHD_KILLEDBY] = 0;
        }
        world.chars[co].data[CHD_DEATHDATE] = world.globals->mdday + world.globals->mdyear * 300;
        world.chars[co].data[CHD_DEATHAREA] = world.chars[co].x + world.chars[co].y * MAPX;
    }

    remove_enemy(co);

    if (world.chars[co].flags & (CF_PLAYER)) {
        world.globals->players_died++;
    } else {
        world.globals->npcs_died++;
    }

    // remember template if we're to respawn this char
    if (world.chars[co].flags & CF_RESPAWN) {
    }

    // really kill co:

    // check for Guardian Angel
    for (n = wimp = 0; n < 20; n++) {
        if ((in = world.chars[co].spell[n]) != 0) {
            chlog(co, "spell active: %s, power of %d", world.items[in].name, world.items[in].power);
            if (world.items[in].temp == SK_WIMPY) {
                wimp = world.items[in].power / 2;
            }
        }
    }

    if (mf & MF_ARENA) {
        wimp = 205;
    }

    // drop all items and money in original place (hehehe...)
    if (world.chars[co].flags & (CF_PLAYER)) {
        // player death: clone char to resurrect him
        for (cc = 1; cc < MAXCHARS; cc++) {
            if (world.chars[cc].used == USE_EMPTY) {
                break;
            }
        }
        if (cc == MAXCHARS) {
            chlog(co, "could not be cloned, all char slots full!");
            return; // BAD kludge! But what can we do?
        }

        world.chars[cc] = world.chars[co];

        if (world.chars[co].gold && wimp < RANDOM(100)) {
            world.chars[co].gold = 0;
        } else {
            world.chars[cc].gold = 0;
        }

        for (n = 0; n < 40; n++) {
            if (!(in = world.chars[co].item[n])) {
                continue;
            }
            if (!do_maygive(cn, 0, in)) {
                world.items[in].used = USE_EMPTY;
                world.chars[co].item[n] = 0;
                world.chars[cc].item[n] = 0;
                continue;
            }
            if (wimp <= RANDOM(100)) {
                world.chars[co].item[n] = 0;
                world.items[in].carried = cc;
                chlog(co, "Dropped %s (t=%d) in Grave", world.items[in].name, world.items[in].temp);
            } else {
                world.chars[cc].item[n] = 0;
            }
        }

        if ((in = world.chars[co].citem) != 0) {
            if (!do_maygive(cn, 0, in)) {
                world.items[in].used = USE_EMPTY;
                world.chars[co].citem = 0;
                world.chars[cc].citem = 0;
            } else {
                if (wimp <= RANDOM(100)) {
                    world.chars[co].citem = 0;
                    world.items[in].carried = cc;
                    chlog(co, "Dropped %s (t=%d) in Grave", world.items[in].name, world.items[in].temp);
                } else {
                    world.chars[cc].citem = 0;
                }
            }
        }

        for (n = 0; n < 20; n++) {
            if (!(in = world.chars[co].worn[n])) {
                continue;
            }
            if (!do_maygive(cn, 0, in)) {
                world.items[in].used = USE_EMPTY;
                world.chars[co].worn[n] = 0;
                world.chars[cc].worn[n] = 0;
                continue;
            }
            if (wimp <= RANDOM(100)) {
                world.chars[co].worn[n] = 0;
                world.items[in].carried = cc;
                chlog(co, "Dropped %s (t=%d) in Grave", world.items[in].name, world.items[in].temp);
            } else {
                world.chars[cc].worn[n] = 0;
            }
        }

        for (n = 0; n < 20; n++) {
            if (!(in = world.chars[co].spell[n])) {
                continue;
            }
            world.chars[co].spell[n] = world.chars[cc].spell[n] = 0;
            world.items[in].used = USE_EMPTY; // destroy spells all the time
        }

        // move evidence (body) away
        if (world.chars[co].x == world.chars[co].temple_x && world.chars[co].y == world.chars[co].temple_y) {
            god_transfer_char(co, world.chars[co].temple_x + 4, world.chars[co].temple_y + 4);
        } else {
            god_transfer_char(co, world.chars[co].temple_x, world.chars[co].temple_y);
        }

        world.chars[co].a_hp = 10000; // come alive! (10hp)
        world.chars[co].status = 0;

        world.chars[co].attack_cn = 0;
        world.chars[co].skill_nr = 0;
        world.chars[co].goto_x = 0;
        world.chars[co].use_nr = 0;
        world.chars[co].misc_action = 0;
        world.chars[co].stunned = 0;
        world.chars[co].retry = 0;
        world.chars[co].current_enemy = 0;
        for (m = 0; m < 4; m++) {
            world.chars[co].enemy[m] = 0;
        }
        plr_reset_status(co);

        if (!(world.chars[co].flags & CF_GOD) && !wimp) {
            tmp = world.chars[co].hp[0] / 10;
            if (world.chars[co].hp[0] - tmp < 50) {
                tmp = world.chars[co].hp[0] - 50;
            }
            if (tmp > 0) {
                do_char_log(co, 0, "You lost %d hitpoints permanently.\n", tmp);
                chlog(co, "Lost %d permanent hitpoints.", tmp);
                while (tmp) {
                    do_lower_hp(co);
                    tmp--;
                }
            } else {
                do_char_log(co, 0, "You would have lost permanent hitpoints, but you're already at the minimum.\n");
            }

            tmp = world.chars[co].mana[0] / 10;
            if (world.chars[co].mana[0] - tmp < 50) {
                tmp = world.chars[co].mana[0] - 50;
            }
            if (tmp > 0) {
                do_char_log(co, 0, "You lost %d mana permanently.\n", tmp);
                chlog(co, "Lost %d permanent mana.", tmp);
                while (tmp) {
                    do_lower_mana(co);
                    tmp--;
                }
            } else {
                do_char_log(co, 0, "You would have lost permanent mana, but you're already at the minimum.\n");
            }

        } else if (wimp && !(mf & MF_ARENA)) {
            do_char_log(co, 1, "Sometimes a Guardian Angel is really helpful...\n");
        }

        do_update_char(co);

        plr_reset_status(cc);
        chlog(cc, "new player body");
        world.chars[cc].player = 0;
        world.chars[cc].flags = CF_BODY;
        world.chars[cc].a_hp = 0;
        world.chars[cc].data[CHD_CORPSEOWNER] = co;
        world.chars[cc].data[CHD_BODY_PLAYER] = 1;
        world.chars[cc].data[CHD_BODY_AGE] = 0;

        world.chars[cc].attack_cn = 0;
        world.chars[cc].skill_nr = 0;
        world.chars[cc].goto_x = 0;
        world.chars[cc].use_nr = 0;
        world.chars[cc].misc_action = 0;
        world.chars[cc].stunned = 0;
        world.chars[cc].retry = 0;
        world.chars[cc].current_enemy = 0;
        for (m = 0; m < 4; m++) {
            world.chars[cc].enemy[m] = 0;
        }
        do_update_char(cc);
        co = cc;
        plr_map_set(co);
    } else if (!(world.chars[co].flags & CF_LABKEEPER)) {
        // NPC death
        plr_reset_status(co);
        if (world.chars[co].flags & CF_USURP) {
            int nr, c2;

            c2 = world.chars[co].data[CHD_USURP];

            if (IS_SANECHAR(c2)) {
                nr = world.chars[co].player;

                world.chars[c2].player = nr;
                player[nr].usnr = c2;
                world.chars[c2].flags &= ~(CF_CCP);

            } else {
                player_exit(world.chars[co].player);
            }
        }
        chlog(co, "new npc body");
        if (world.chars[co].flags & CF_RESPAWN) {
            world.chars[co].flags = CF_BODY | CF_RESPAWN;
        } else {
            world.chars[co].flags = CF_BODY;
        }
        world.chars[co].a_hp = 0;
#ifdef KILLERONLY
        if ((cc = world.chars[cn].data[CHD_MASTER]) != 0 && (world.chars[cc].flags & (CF_PLAYER))) {
            world.chars[co].data[CHD_CORPSEOWNER] = cc;
        } else if (world.chars[cn].flags & (CF_PLAYER)) {
            world.chars[co].data[CHD_CORPSEOWNER] = cn;
        } else {
            world.chars[co].data[CHD_CORPSEOWNER] = 0;
        }
#else
        world.chars[co].data[CHD_CORPSEOWNER] = 0;
#endif
        world.chars[co].data[CHD_BODY_PLAYER] = 0;
        world.chars[co].data[CHD_BODY_AGE] = 0;

        world.chars[co].attack_cn = 0;
        world.chars[co].skill_nr = 0;
        world.chars[co].goto_x = 0;
        world.chars[co].use_nr = 0;
        world.chars[co].misc_action = 0;
        world.chars[co].stunned = 0;
        world.chars[co].retry = 0;
        world.chars[co].current_enemy = 0;
        for (m = 0; m < 4; m++) {
            world.chars[co].enemy[m] = 0;
        }

        for (n = 0; n < 20; n++) {
            if (!(in = world.chars[co].spell[n])) {
                continue;
            }
            world.chars[co].spell[n] = 0;
            world.items[in].used = USE_EMPTY; // destroy spells all the time
        }
        // if killer is a player, check for special items in grave
        if (IS_SANEPLAYER(cn)) {
            do_ransack_corpse(cn, co, "You notice %s tumble into the grave of your victim.\n");
        }
        do_update_char(co);
    } else // CF_LABKEEPER
    {
        int z;

        plr_map_remove(co);

        god_destroy_items(co);
        world.chars[co].citem = 0;
        world.chars[co].gold = 0;
        for (z = 0; z < 40; z++) {
            world.chars[co].item[z] = 0;
        }
        for (z = 0; z < 20; z++) {
            world.chars[co].worn[z] = 0;
        }

        world.chars[co].used = USE_EMPTY;
        use_labtransfer2(cn, co);

        return;
    }
    // show death and tomb animations and schedule respawn
    fn = fx_add_effect(FX_DEATHMIST, 0, world.chars[co].x, world.chars[co].y, co);
    world.effects[fn].data[FXD_KILLER] = cn;
}

int do_char_can_flee(int cn)
{
    int per = 0, co, ste, m, chance;

    for (m = 0; m < 4; m++) {
        if ((co = world.chars[cn].enemy[m]) != 0 && world.chars[co].current_enemy != cn) {
            world.chars[cn].enemy[m] = 0;
        }
    }

    for (m = 0; m < 4; m++) {
        if ((co = world.chars[cn].enemy[m]) != 0 && world.chars[co].attack_cn != cn) {
            world.chars[cn].enemy[m] = 0;
        }
    }

    if (!world.chars[cn].enemy[0] && !world.chars[cn].enemy[1] && !world.chars[cn].enemy[2] &&
        !world.chars[cn].enemy[3]) {
        return 1;
    }

    if (world.chars[cn].escape_timer) {
        return 0;
    }

    for (m = 0; m < 4; m++) {
        if ((co = world.chars[cn].enemy[m]) != 0) {
            per += world.chars[co].skill[SK_PERCEPT][5];
        }
    }

    ste = world.chars[cn].skill[SK_STEALTH][5];

    chance = ste * 15 / per;
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 18) {
        chance = 18;
    }

    if (RANDOM(20) <= chance) {
        do_char_log(cn, 1, "You manage to escape!\n");
        for (m = 0; m < 4; m++) {
            world.chars[cn].enemy[m] = 0;
        }
        remove_enemy(cn);
        return 1;
    }

    world.chars[cn].escape_timer = TICKS;
    do_char_log(cn, 0, "You cannot escape!\n");

    return 0;
}

static void add_enemy(int cn, int co)
{
    if (world.chars[cn].enemy[0] != co && world.chars[cn].enemy[1] != co && world.chars[cn].enemy[2] != co &&
        world.chars[cn].enemy[3] != co) {
        if (!world.chars[cn].enemy[0]) {
            world.chars[cn].enemy[0] = co;
        } else if (!world.chars[cn].enemy[1]) {
            world.chars[cn].enemy[1] = co;
        } else if (!world.chars[cn].enemy[2]) {
            world.chars[cn].enemy[2] = co;
        } else if (!world.chars[cn].enemy[3]) {
            world.chars[cn].enemy[3] = co;
        }
    }
}

int get_fight_skill(int cn)
{
    int in;

    in = world.chars[cn].worn[WN_RHAND];
    if (!in) {
        return max(world.chars[cn].skill[SK_KARATE][5], world.chars[cn].skill[SK_HAND][5]);
    }

    if (world.items[in].flags & IF_WP_SWORD) {
        return world.chars[cn].skill[SK_SWORD][5];
    }
    if (world.items[in].flags & IF_WP_DAGGER) {
        return world.chars[cn].skill[SK_DAGGER][5];
    }
    if (world.items[in].flags & IF_WP_AXE) {
        return world.chars[cn].skill[SK_AXE][5];
    }
    if (world.items[in].flags & IF_WP_STAFF) {
        return world.chars[cn].skill[SK_STAFF][5];
    }
    if (world.items[in].flags & IF_WP_TWOHAND) {
        return world.chars[cn].skill[SK_TWOHAND][5];
    }

    return max(world.chars[cn].skill[SK_KARATE][5], world.chars[cn].skill[SK_HAND][5]);
}

void do_give_exp(int cn, int p, int gflag, int rank)
{
    int n, c, co, s, master;

    if (p < 0) {
        xlog("PANIC: do_give_exp got negative amount");
        return;
    }

    if (gflag) {
        if (world.chars[cn].flags & (CF_PLAYER)) {
            for (n = 1, c = 1; n < 10; n++) {
                if ((co = world.chars[cn].data[n]) != 0 && isgroup(co, cn) && do_char_can_see(cn, co)) {
                    c++;
                }
            }

            for (n = 1, s = 0; n < 10; n++) {
                if ((co = world.chars[cn].data[n]) != 0 && isgroup(co, cn) && do_char_can_see(cn, co)) {
                    do_give_exp(co, p / c, 0, rank);
                    s += p / c;
                }
            }
            do_give_exp(cn, p - s, 0, rank);
        } else // we're an NPC
        {
            if ((co = world.chars[cn].data[CHD_MASTER]) != 0) // we are the follower of someone
            {
                do_give_exp(cn, p, 0, rank);
                if ((master = world.chars[cn].data[CHD_MASTER]) > 0 && master < MAXCHARS &&
                    world.chars[master].points_tot > world.chars[cn].points_tot) {
                    world.chars[cn].data[NPD_EXP] += scale_exps2(master, rank, p);
                } else {
                    world.chars[cn].data[NPD_EXP] += scale_exps2(cn, rank, p);
                }
            }
        }
    } else {
        if (rank >= 0 && rank <= 24) {
            if ((master = world.chars[cn].data[CHD_MASTER]) > 0 && master < MAXCHARS &&
                world.chars[master].points_tot > world.chars[cn].points_tot) {
                p = scale_exps2(master, rank, p);
            } else {
                p = scale_exps2(cn, rank, p);
            }
        }
        if (p) {
            world.chars[cn].points += p;
            world.chars[cn].points_tot += p;
            do_char_log(cn, 1, "You get %d experience points.\n", p);

            do_char_log(cn, 1, "Experience until next rank: %d\n", points_tolevel(world.chars[cn].points_tot));
            do_notify_char(cn, NT_GOTEXP, p, 0, 0, 0);
            chlog(cn, "Gets %d EXP", p);
            do_update_char(cn);
            do_check_new_level(cn);
        }
    }
}

// right now we know only four types: 0=normal, 1=blast, 2=holy water/staff of kill undead, 3=gethit
// returns actual damage done
int do_hurt(int cn, int co, int dam, int type)
{
    int tmp = 0, n, in, rank = 0, noexp = 0;
    unsigned long long mf;

    mf = world.map[world.chars[co].x + world.chars[co].y * MAPX].flags;
    if (cn) {
        mf |= world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags;
    }

    if (world.chars[co].flags & CF_BODY) {
        return 0;
    }

    if (world.chars[co].flags & (CF_PLAYER)) {
        item_damage_armor(co, dam);
    }

    if (!(world.chars[cn].flags & CF_PLAYER) && world.chars[cn].data[CHD_MASTER] == co) {
        noexp = 1;
    }

    // no exp for killing players
    if (world.chars[co].flags & CF_PLAYER) {
        noexp = 1;
    }

    // no exp for killing ghosts
    if (world.chars[co].temp == CT_COMPANION && !(world.chars[co].flags & CF_THRALL)) {
        noexp = 1;
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].spell[n]) != 0) {
            if (world.items[in].temp == SK_MSHIELD) {
                tmp = world.items[in].active / 1024 + 1;

                tmp = (dam + tmp - world.chars[co].armor) * 5;

                if (tmp > 0) {
                    if ((unsigned int)tmp >= world.items[in].active) {
                        world.chars[co].spell[n] = 0;
                        world.items[in].used = 0;
                        do_update_char(co);
                    } else {
                        world.items[in].active -= tmp;
                        world.items[in].armor[1] = world.items[in].active / 1024 + 1;
                        world.items[in].power = world.items[in].active / 256;
                        do_update_char(co);
                    }
                }
            }
        }
    }

    if (type == 0) {
        dam -= world.chars[co].armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 250;
        }
    } else if (type == 3) {
        dam *= 1000;
    } else {
        dam -= world.chars[co].armor;
        if (dam < 0) {
            dam = 0;
        } else {
            dam *= 750;
        }
    }

    if (world.chars[co].flags & CF_IMMORTAL) {
        dam = 0;
    }

    if (type != 3) {
        do_area_notify(cn, co, world.chars[cn].x, world.chars[cn].y, NT_SEEHIT, cn, co, 0, 0);
        do_notify_char(co, NT_GOTHIT, cn, dam / 1000, 0, 0);
        do_notify_char(cn, NT_DIDHIT, co, dam / 1000, 0, 0);
    }

    if (dam < 1) {
        return 0;
    }

    // give some EXPs to the attacker for a succesful blow:

    if (type != 2 && type != 3 && !noexp) {
        tmp = dam / 4000;
        if (tmp > 0 && cn) {
            tmp = scale_exps(cn, co, tmp);
            if (tmp > 0) {
                world.chars[cn].points += tmp;
                world.chars[cn].points_tot += tmp;
                do_check_new_level(cn);
            }
        }
    }

    if (type != 1) {
        if (dam < 10000) {
            world.map[world.chars[co].x + world.chars[co].y * MAPX].flags |= MF_GFX_INJURED;
            fx_add_effect(FX_INJURED, 8, world.chars[co].x, world.chars[co].y, 0);
        } else if (dam < 30000) {
            world.map[world.chars[co].x + world.chars[co].y * MAPX].flags |= MF_GFX_INJURED | MF_GFX_INJURED1;
            fx_add_effect(FX_INJURED, 8, world.chars[co].x, world.chars[co].y, 0);
        } else if (dam < 50000) {
            world.map[world.chars[co].x + world.chars[co].y * MAPX].flags |= MF_GFX_INJURED | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, world.chars[co].x, world.chars[co].y, 0);
        } else {
            world.map[world.chars[co].x + world.chars[co].y * MAPX].flags |=
                    MF_GFX_INJURED | MF_GFX_INJURED1 | MF_GFX_INJURED2;
            fx_add_effect(FX_INJURED, 8, world.chars[co].x, world.chars[co].y, 0);
        }
    }

    if (world.chars[co].a_hp - dam < 500 && world.chars[co].luck >= 100 && !(mf & MF_ARENA) &&
        RANDOM(10000) < 5000 + world.chars[co].luck) {
        world.chars[co].a_hp = world.chars[co].hp[5] * 500;
        world.chars[co].luck /= 2;
        do_char_log(co, 0,
                    "A god reached down and saved you from the killing blow. You must have done the gods a favor "
                    "sometime in the past!\n");
        do_area_log(co, 0, world.chars[co].x, world.chars[co].y, 0,
                    "A god reached down and saved %s from the killing blow.\n", world.chars[co].reference);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);
        god_transfer_char(co, world.chars[co].temple_x, world.chars[co].temple_y);
        fx_add_effect(FX_GOODMAGIC, 0, world.chars[co].x, world.chars[co].y, 0);

        chlog(co, "Saved by the Gods (new luck=%d)", world.chars[co].luck);
        world.chars[co].data[CHD_SAVED]++;

        do_notify_char(cn, NT_DIDKILL, co, 0, 0, 0);
        do_area_notify(cn, co, world.chars[cn].x, world.chars[cn].y, NT_SEEKILL, cn, co, 0, 0);

    } else {
        world.chars[co].a_hp -= dam;
    }

    if (world.chars[co].a_hp < 8000 && world.chars[co].a_hp >= 500) {
        do_char_log(co, 0, "You're almost dead... Give running a try!\n");
    }

    if (world.chars[co].a_hp < 500) {
        do_area_log(cn, co, world.chars[cn].x, world.chars[cn].y, 0, "%s is dead!\n", world.chars[co].reference);
        do_char_log(cn, 0, "You killed %s.\n", world.chars[co].reference);
        if (world.chars[cn].flags & CF_INVISIBLE) {
            do_char_log(co, 0, "Oh dear, that blow was fatal. Somebody killed you...\n");
        } else {
            do_char_log(co, 0, "Oh dear, that blow was fatal. %s killed you...\n", world.chars[cn].name);
        }
        do_notify_char(cn, NT_DIDKILL, co, 0, 0, 0);
        do_area_notify(cn, co, world.chars[cn].x, world.chars[cn].y, NT_SEEKILL, cn, co, 0, 0);

        if (type != 2 && cn && !(mf & MF_ARENA) && !noexp) {
            tmp = do_char_score(co);
            rank = points2rank(world.chars[co].points_tot);

            if (!world.chars[co].skill[SK_MEDIT][0]) {
                for (n = 0; n < 20; n++) {
                    if ((in = world.chars[co].spell[n])) {
                        if (world.items[in].temp == SK_PROTECT || world.items[in].temp == SK_ENHANCE ||
                            world.items[in].temp == SK_BLESS) {
                            tmp += tmp / 5;
                        }
                    }
                }
            }
        }
        do_char_killed(cn, co);

        if (type != 2 && cn && cn != co && !(mf & MF_ARENA) && !noexp) {
            do_give_exp(cn, tmp, 1, rank);
        }

        world.chars[cn].cerrno = ERR_SUCCESS;
    } else {
        if (type == 0 && world.chars[co].gethit_dam > 0) {
            do_hurt(co, cn, RANDOM(world.chars[co].gethit_dam) + 1, 3);
        }
    }

    return dam / 1000;
}

void do_attack(int cn, int co, int surround)
{
    int hit, dam = 0, die, m, odam = 0;
    int chance, s1, s2, bonus = 0, diff;

    if (!may_attack_msg(cn, co, 1)) {
        chlog(cn, "Prevented from attacking %s (%d)", world.chars[co].name, co);
        world.chars[cn].attack_cn = 0;
        world.chars[cn].cerrno = ERR_FAILED;
        return;
    }

    if (world.chars[co].flags & CF_STONED) {
        world.chars[cn].attack_cn = 0;
        world.chars[cn].cerrno = ERR_FAILED;
        return;
    }

    if (world.chars[cn].current_enemy != co) {
        world.chars[cn].current_enemy = co; // reset current_enemy whenever char does something different !!!

        chlog(cn, "Attacks %s (%d)", world.chars[co].name, co);
    }

    add_enemy(co, cn);

    s1 = get_fight_skill(cn);
    s2 = get_fight_skill(co);

    if (world.globals->flags & GF_MAYHEM) {
        if (!(world.chars[cn].flags & CF_PLAYER)) {
            s1 += 10;
        }
        if (!(world.chars[co].flags & CF_PLAYER)) {
            s2 += 10;
        }
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        if (world.chars[cn].luck < 0) {
            s1 += world.chars[cn].luck / 250 - 1;
        }
    }

    if (world.chars[co].flags & (CF_PLAYER)) {
        if (world.chars[co].luck < 0) {
            s2 += world.chars[co].luck / 250 - 1;
        }
    }

    if (!is_facing(co, cn)) {
        s2 -= 10;
    }
    if (is_back(co, cn)) {
        s2 -= 10;
    }

    if (world.chars[co].stunned || !world.chars[co].attack_cn) {
        s2 -= 10;
    }

    diff = s1 - s2;

    if (diff < -40) {
        chance = 1;
        bonus = -16;
    } else if (diff < -36) {
        chance = 2;
        bonus = -8;
    } else if (diff < -32) {
        chance = 3;
        bonus = -4;
    } else if (diff < -28) {
        chance = 4;
        bonus = -2;
    } else if (diff < -24) {
        chance = 5;
        bonus = -1;
    } else if (diff < -20) {
        chance = 6;
    } else if (diff < -16) {
        chance = 7;
    } else if (diff < -12) {
        chance = 8;
    } else if (diff < -8) {
        chance = 9;
    } else if (diff < -4) {
        chance = 10;
    } else if (diff < 0) {
        chance = 11;
    } else if (diff == 0) {
        chance = 12;
    } else if (diff < 4) {
        chance = 13;
    } else if (diff < 8) {
        chance = 14;
    } else if (diff < 12) {
        chance = 15;
    } else if (diff < 16) {
        chance = 16;
        bonus = 1;
    } else if (diff < 20) {
        chance = 17;
        bonus = 2;
    } else if (diff < 24) {
        chance = 18;
        bonus = 3;
    } else if (diff < 28) {
        chance = 19;
        bonus = 4;
    } else if (diff < 32) {
        chance = 19;
        bonus = 5;
    } else if (diff < 36) {
        chance = 19;
        bonus = 10;
    } else if (diff < 40) {
        chance = 19;
        bonus = 15;
    } else {
        chance = 19;
        bonus = 20;
    }

    /* chance=get_fight_skill(cn)*12/get_fight_skill(co);

	   if (chance<1) chance=1;
	   if (chance>19) chance=19; */

    die = RANDOM(20) + 1;
    if (die <= chance) {
        hit = 1;
    } else {
        hit = 0;
    }

    if (hit) {
        dam = world.chars[cn].weapon + RANDOM(6) + 1;
        if (world.chars[cn].attrib[AT_STREN][5] > 3) {
            dam += RANDOM(world.chars[cn].attrib[AT_STREN][5] / 2);
        }
        if (die == 2) {
            dam += RANDOM(6) + 1;
        }
        if (die == 1) {
            dam += RANDOM(6) + RANDOM(6) + 2;
        }
        odam = dam;
        dam += bonus;

        if (world.chars[cn].flags & (CF_PLAYER)) {
            item_damage_weapon(cn, dam);
        }

        dam = do_hurt(cn, co, dam, 0);

        if (dam < 1) {
            do_area_sound(co, 0, world.chars[co].x, world.chars[co].y, world.chars[cn].sound + 3);
            char_play_sound(co, world.chars[cn].sound + 3, -150, 0);
        } else {
            do_area_sound(co, 0, world.chars[co].x, world.chars[co].y, world.chars[cn].sound + 4);
            char_play_sound(co, world.chars[cn].sound + 4, -150, 0);
        }
        if (surround && world.chars[cn].skill[SK_SURROUND][0]) {
            m = world.chars[cn].x + world.chars[cn].y * MAPX;
            if ((co = world.map[m + 1].ch) != 0 && world.chars[co].attack_cn == cn) {
                if (world.chars[cn].skill[SK_SURROUND][5] + RANDOM(20) > get_fight_skill(co)) {
                    do_hurt(cn, co, odam - odam / 4, 0);
                }
            }
            if ((co = world.map[m - 1].ch) != 0 && world.chars[co].attack_cn == cn) {
                if (world.chars[cn].skill[SK_SURROUND][5] + RANDOM(20) > get_fight_skill(co)) {
                    do_hurt(cn, co, odam - odam / 4, 0);
                }
            }
            if ((co = world.map[m + MAPX].ch) != 0 && world.chars[co].attack_cn == cn) {
                if (world.chars[cn].skill[SK_SURROUND][5] + RANDOM(20) > get_fight_skill(co)) {
                    do_hurt(cn, co, odam - odam / 4, 0);
                }
            }
            if ((co = world.map[m - MAPX].ch) != 0 && world.chars[co].attack_cn == cn) {
                if (world.chars[cn].skill[SK_SURROUND][5] + RANDOM(20) > get_fight_skill(co)) {
                    do_hurt(cn, co, odam - odam / 4, 0);
                }
            }
        }
    } else {
        do_area_sound(co, 0, world.chars[co].x, world.chars[co].y, world.chars[cn].sound + 5);
        char_play_sound(co, world.chars[cn].sound + 5, -150, 0);

        do_area_notify(cn, co, world.chars[cn].x, world.chars[cn].y, NT_SEEMISS, cn, co, 0, 0);
        do_notify_char(co, NT_GOTMISS, cn, 0, 0, 0);
        do_notify_char(cn, NT_DIDMISS, co, 0, 0, 0);
    }
}

int do_maygive(int cn, int co, int in)
{
    if (in < 1 || in >= MAXITEM) {
        return 1;
    }

    if (world.items[in].temp == IT_LAGSCROLL) {
        return 0; // lag scroll
    }
    return 1;
}

void do_give(int cn, int co)
{
    int tmp, in;

    if (!world.chars[cn].citem) {
        world.chars[cn].cerrno = ERR_FAILED;
        return;
    }
    in = world.chars[cn].citem;

    world.chars[cn].cerrno = ERR_SUCCESS;

    do_update_char(cn);
    do_update_char(co);

    if (in & 0x80000000) {
        tmp = in & 0x7FFFFFFF;
        world.chars[co].gold += tmp;
        do_char_log(cn, 1, "You give the gold to %s.\n", world.chars[co].name);
        do_char_log(co, 0, "You got %dG %dS from %s.\n", tmp / 100, tmp % 100, world.chars[cn].name);
        if (world.chars[cn].flags & (CF_PLAYER)) {
            chlog(cn, "Gives %s (%d) %dG %dS", world.chars[co].name, co, tmp / 100, tmp % 100);
        }

        do_notify_char(co, NT_GIVE, cn, 0, tmp, 0);

        world.chars[cn].citem = 0;

        do_update_char(cn);

        return;
    }

    if (!do_maygive(cn, co, in)) {
        do_char_log(cn, 0, "You're not allowed to do that!\n");
        world.chars[cn].misc_action = DR_IDLE;
        return;
    }

    chlog(cn, "Gives %s (%d) to %s (%d)", world.items[in].name, in, world.chars[co].name, co);

    if (world.items[in].driver == IDR_HOLYWATER && (world.chars[co].flags & CF_UNDEAD)) {
        if (world.chars[cn].flags & CF_NOMAGIC) {
            do_char_log(cn, 0, "It doesn't work! An evil aura is present.\n");
            world.chars[cn].misc_action = DR_IDLE;
            return;
        }
        do_hurt(cn, co, world.items[in].data[IDD_HOLYWATER_DAMAGE], 2);
        world.items[in].used = USE_EMPTY;
        world.chars[cn].citem = 0;
        return;
    }

    if ((world.chars[co].flags & (CF_PLAYER)) && (world.items[in].flags & IF_SHOPDESTROY)) {
        do_char_log(cn, 0, "Beware! The gods see what you're doing.\n");
    }

    if (world.chars[co].citem) {
        tmp = god_give_char(in, co);

        if (tmp) {
            world.chars[cn].citem = 0;
            do_char_log(cn, 1, "You give %s to %s.\n", world.items[in].name, world.chars[co].name);
        } else {
            world.chars[cn].misc_action = DR_IDLE;
        }
    } else {
        world.chars[cn].citem = 0;
        world.chars[co].citem = in;
        world.items[in].carried = co;

        do_update_char(cn);

        do_char_log(cn, 1, "You give %s to %s.\n", world.items[in].name, world.chars[co].name);
    }
    do_notify_char(co, NT_GIVE, cn, in, 0, 0);
}

int invis_level(int cn)
{
    if (world.chars[cn].flags & CF_GREATERINV) {
        return 15;
    }
    if (world.chars[cn].flags & CF_GOD) {
        return 10;
    }
    if (world.chars[cn].flags & (CF_IMP | CF_USURP)) {
        return 5;
    }
    if (world.chars[cn].flags & CF_STAFF) {
        return 2;
    }
    return 1;
}

int do_char_can_see(int cn, int co)
{
    int d, d1, d2, light, rd;
    unsigned long long prof;

    if (cn == co) {
        return 1;
    }

    if (world.chars[co].used != USE_ACTIVE) {
        return 0;
    }
    if ((world.chars[co].flags & CF_INVISIBLE) && invis_level(cn) < invis_level(co)) {
        return 0;
    }
    if (world.chars[co].flags & CF_BODY) {
        return 0;
    }

    prof = game().profiler.start();

    // raw distance:
    d1 = abs(world.chars[cn].x - world.chars[co].x);

    d2 = abs(world.chars[cn].y - world.chars[co].y);

    rd = d = d1 * d1 + d2 * d2;

    if (d > 1000) {
        game().profiler.stop(21, prof);
        return 0;
    } // save some time...

    // modify by perception and stealth:
    if (world.chars[co].mode == 0) {
        d = (d * (world.chars[co].skill[SK_STEALTH][5] + 20)) / 20;
    } else if (world.chars[co].mode == 1) {
        d = (d * (world.chars[co].skill[SK_STEALTH][5] + 50)) / 50;
    } else {
        d = (d * (world.chars[co].skill[SK_STEALTH][5] + 100)) / 100;
    }

    d -= world.chars[cn].skill[SK_PERCEPT][5] * 2;

    // modify by light:
    if (!(world.chars[cn].flags & CF_INFRARED)) {
        light = max(world.map[world.chars[co].x + world.chars[co].y * MAPX].light,
                    check_dlight(world.chars[co].x, world.chars[co].y));
        light = do_char_calc_light(cn, light);

        if (light == 0) {
            game().profiler.stop(21, prof);
            return 0;
        }
        if (light > 64) {
            light = 64;
        }
        d += (64 - light) * 2;
    }

    if (rd < 3 && d > 70) {
        d = 70;
    }
    if (d > 200) {
        game().profiler.stop(21, prof);
        return 0;
    }

    if (!game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.chars[co].x,
                                   world.chars[co].y, 15)) {
        game().profiler.stop(21, prof);
        return 0;
    }

    game().profiler.stop(21, prof);

    if (d < 1) {
        return 1;
    }

    return d;
}

int do_char_can_see_item(int cn, int in)
{
    int d, d1, d2, light, rd;
    unsigned long long prof;

    if (world.items[in].used != USE_ACTIVE) {
        return 0;
    }

    // raw distance:
    d1 = abs(world.chars[cn].x - world.items[in].x);

    d2 = abs(world.chars[cn].y - world.items[in].y);

    rd = d = d1 * d1 + d2 * d2;

    if (d > 1000) {
        return 0; // save some time...
    }
    prof = game().profiler.start();

    // modify by perception
    d += 50 - world.chars[cn].skill[SK_PERCEPT][5] * 2;

    // modify by light:
    if (!(world.chars[cn].flags & CF_INFRARED)) {
        light = max(world.map[world.items[in].x + world.items[in].y * MAPX].light,
                    check_dlight(world.items[in].x, world.items[in].y));
        light = do_char_calc_light(cn, light);

        if (light == 0) {
            game().profiler.stop(22, prof);
            return 0;
        }
        if (light > 64) {
            light = 64;
        }
        d += (64 - light) * 3;
    }

    if (world.items[in].flags & IF_HIDDEN) {
        d += world.items[in].data[IDD_HIDDEN_DIFFICULTY];
    } else if (rd < 3 && d > 200) {
        d = 200;
    }

    if (d > 200) {
        game().profiler.stop(22, prof);
        return 0;
    }

    if (!game().visibility.can_see(Character(cn), world.chars[cn].x, world.chars[cn].y, world.items[in].x,
                                   world.items[in].y, 15)) {
        game().profiler.stop(22, prof);
        return 0;
    }

    game().profiler.stop(22, prof);

    if (d < 1) {
        return 1;
    }

    return d;
}

void do_update_char(int cn)
{
    world.chars[cn].flags |= (CF_UPDATE | CF_SAVEME);
}

void really_update_char(int cn)
{
    int n, m, oldlight, z, sublight = 0;
    int hp = 0, end = 0, mana = 0, weapon = 0, armor = 0, light = 0, gethit = 0, infra = 0;
    int attrib[5];
    int skill[50];
    unsigned long long prof;

    prof = game().profiler.start();

    world.chars[cn].flags &= ~(CF_NOHPREG | CF_NOENDREG | CF_NOMANAREG);
    world.chars[cn].sprite_override = 0;

    m = world.chars[cn].x + world.chars[cn].y * MAPX;

    if ((world.map[m].flags & MF_NOMAGIC) && !char_wears_item(cn, 466) && !char_wears_item(cn, 481)) {
        if (!(world.chars[cn].flags & CF_NOMAGIC)) {
            world.chars[cn].flags |= CF_NOMAGIC;
            remove_spells(cn);
            do_char_log(cn, 0, "You feel your magic fail.\n");
        }
    } else {
        if (world.chars[cn].flags & CF_NOMAGIC) {
            world.chars[cn].flags &= ~CF_NOMAGIC;
            do_update_char(cn);
            do_char_log(cn, 0, "You feel your magic return.\n");
        }
    }

    oldlight = world.chars[cn].light;

    for (n = 0; n < 5; n++) {
        world.chars[cn].attrib[n][4] = 0;
        attrib[n] = 0;
    }

    world.chars[cn].hp[4] = 0;
    hp = 0;
    world.chars[cn].end[4] = 0;
    end = 0;
    world.chars[cn].mana[4] = 0;
    mana = 0;

    for (n = 0; n < 50; n++) {
        world.chars[cn].skill[n][4] = 0;
        skill[n] = 0;
    }

    world.chars[cn].armor = 0;
    armor = 0;
    world.chars[cn].weapon = 0;
    weapon = 0;
    world.chars[cn].gethit_dam = 0;
    gethit = 0;
    world.chars[cn].stunned = 0;
    world.chars[cn].light = 0;
    light = 0;

    for (n = 0; n < 20; n++) {
        if (!world.chars[cn].worn[n]) {
            continue;
        }
        m = world.chars[cn].worn[n];

        if (!(world.chars[cn].flags & CF_NOMAGIC)) {
            for (z = 0; z < 5; z++) {
                if (world.items[m].active) {
                    attrib[z] += world.items[m].attrib[z][1];
                } else {
                    attrib[z] += world.items[m].attrib[z][0];
                }
            }

            if (world.items[m].active) {
                hp += world.items[m].hp[1];
            } else {
                hp += world.items[m].hp[0];
            }

            if (world.items[m].active) {
                end += world.items[m].end[1];
            } else {
                end += world.items[m].end[0];
            }

            if (world.items[m].active) {
                mana += world.items[m].mana[1];
            } else {
                mana += world.items[m].mana[0];
            }

            for (z = 0; z < 50; z++) {
                if (world.items[m].active) {
                    skill[z] += world.items[m].skill[z][1];
                } else {
                    skill[z] += world.items[m].skill[z][0];
                }
            }
        }

        if (world.items[m].active) {
            armor += world.items[m].armor[1];
            gethit += world.items[m].gethit_dam[1];
            if (world.items[m].weapon[1] > weapon) {
                weapon = world.items[m].weapon[1];
            }
            if (world.items[m].light[1] > light) {
                light = world.items[m].light[1];
            } else if (world.items[m].light[1] < 0) {
                sublight -= world.items[m].light[1];
            }
        } else {
            armor += world.items[m].armor[0];
            gethit += world.items[m].gethit_dam[0];
            if (world.items[m].weapon[0] > weapon) {
                weapon = world.items[m].weapon[0];
            }
            if (world.items[m].light[0] > light) {
                light = world.items[m].light[0];
            } else if (world.items[m].light[0] < 0) {
                sublight -= world.items[m].light[0];
            }
        }
    }

    armor += world.chars[cn].armor_bonus;
    weapon += world.chars[cn].weapon_bonus;
    gethit += world.chars[cn].gethit_bonus;
    light += world.chars[cn].light_bonus;

    if (!(world.chars[cn].flags & CF_NOMAGIC)) {
        for (n = 0; n < 20; n++) {
            if (!world.chars[cn].spell[n]) {
                continue;
            }
            m = world.chars[cn].spell[n];

            for (z = 0; z < 5; z++) {
                attrib[z] += world.items[m].attrib[z][1];
            }

            hp += world.items[m].hp[1];
            end += world.items[m].end[1];
            mana += world.items[m].mana[1];

            for (z = 0; z < 50; z++) {
                skill[z] += world.items[m].skill[z][1];
            }

            armor += world.items[m].armor[1];
            weapon += world.items[m].weapon[1];
            if (world.items[m].light[1] > light) {
                light = world.items[m].light[1];
            } else if (world.items[m].light[1] < 0) {
                sublight -= world.items[m].light[1];
            }

            if (world.items[m].temp == SK_STUN || world.items[m].temp == SK_WARCRY2) {
                world.chars[cn].stunned = 1;
            }

            if (world.items[m].hp[0] < 0) {
                world.chars[cn].flags |= CF_NOHPREG;
            }
            if (world.items[m].end[0] < 0) {
                world.chars[cn].flags |= CF_NOENDREG;
            }
            if (world.items[m].mana[0] < 0) {
                world.chars[cn].flags |= CF_NOMANAREG;
            }

            if (world.items[m].sprite_override) {
                world.chars[cn].sprite_override = world.items[m].sprite_override;
            }

            if (world.items[m].temp == IT_INFRA_GREEN) {
                infra |= 1;
            }
            if (world.items[m].temp == IT_INFRA_RED) {
                infra |= 2;
            }
            if (world.items[m].temp == IT_INFRA_BLUE) {
                infra |= 4;
            }
            if (world.items[m].temp == IT_INFRA_BROWN) {
                infra |= 8;
            }
        }
    }

    for (z = 0; z < 5; z++) {
        attrib[z] = (int)world.chars[cn].attrib[z][0] + (int)world.chars[cn].attrib[z][1] + attrib[z];
        if (attrib[z] < 1) {
            attrib[z] = 1;
        }
        if (attrib[z] > 250) {
            attrib[z] = 250;
        }
        world.chars[cn].attrib[z][5] = attrib[z];
    }

    hp = (int)world.chars[cn].hp[0] + (int)world.chars[cn].hp[1] + hp;
    if (hp < 10) {
        hp = 10;
    }
    if (hp > 999) {
        hp = 999;
    }
    world.chars[cn].hp[5] = hp;

    end = (int)world.chars[cn].end[0] + (int)world.chars[cn].end[1] + end;
    if (end < 10) {
        end = 10;
    }
    if (end > 999) {
        end = 999;
    }
    world.chars[cn].end[5] = end;

    mana = (int)world.chars[cn].mana[0] + (int)world.chars[cn].mana[1] + mana;
    if (mana < 10) {
        mana = 10;
    }
    if (mana > 999) {
        mana = 999;
    }
    world.chars[cn].mana[5] = mana;

    if (world.chars[cn].flags & (CF_PLAYER)) {
        if (infra == 15 && !(world.chars[cn].flags & CF_INFRARED)) {
            world.chars[cn].flags |= CF_INFRARED;
            do_char_log(cn, 0, "You can see in the dark!\n");
        }
        if (infra != 15 && (world.chars[cn].flags & CF_INFRARED) && !(world.chars[cn].flags & CF_GOD)) {
            world.chars[cn].flags &= ~CF_INFRARED;
            do_char_log(cn, 0, "You can no longer see in the dark!\n");
        }
    }

    for (z = 0; z < 50; z++) {
        skill[z] = (int)world.chars[cn].skill[z][0] + (int)world.chars[cn].skill[z][1] + skill[z];

        skill[z] += ((int)world.chars[cn].attrib[skilltab[z].attrib[0]][5] +
                     (int)world.chars[cn].attrib[skilltab[z].attrib[1]][5] +
                     (int)world.chars[cn].attrib[skilltab[z].attrib[2]][5]) /
                    5;

        if (skill[z] < 1) {
            skill[z] = 1;
        }
        if (skill[z] > 250) {
            skill[z] = 250;
        }
        world.chars[cn].skill[z][5] = skill[z];
    }

    if (armor < 0) {
        armor = 0;
    }
    if (armor > 250) {
        armor = 250;
    }
    world.chars[cn].armor = armor;

    if (weapon < 0) {
        weapon = 0;
    }
    if (weapon > 250) {
        weapon = 250;
    }
    world.chars[cn].weapon = weapon;

    if (gethit < 0) {
        gethit = 0;
    }
    if (gethit > 250) {
        gethit = 250;
    }
    world.chars[cn].gethit_dam = gethit;

    light -= sublight;
    if (light < 0) {
        light = 0;
    }
    if (light > 250) {
        light = 250;
    }
    world.chars[cn].light = light;

    n = 10;
    if (world.chars[cn].mode == 0) {
        n = (world.chars[cn].attrib[AT_AGIL][5] + world.chars[cn].attrib[AT_STREN][5]) / 50 +
            world.chars[cn].speed_mod + 12;
    }
    if (world.chars[cn].mode == 1) // normal
    {
        n = (world.chars[cn].attrib[AT_AGIL][5] + world.chars[cn].attrib[AT_STREN][5]) / 50 +
            world.chars[cn].speed_mod + 14;
    }
    if (world.chars[cn].mode == 2) // fast
    {
        n = (world.chars[cn].attrib[AT_AGIL][5] + world.chars[cn].attrib[AT_STREN][5]) / 50 +
            world.chars[cn].speed_mod + 16;
    }

    world.chars[cn].speed = 20 - n;

    if (world.chars[cn].speed < 0) {
        world.chars[cn].speed = 0;
    }
    if (world.chars[cn].speed > 19) {
        world.chars[cn].speed = 19;
    }

    if (world.chars[cn].a_hp > world.chars[cn].hp[5] * 1000) {
        world.chars[cn].a_hp = world.chars[cn].hp[5] * 1000;
    }
    if (world.chars[cn].a_end > world.chars[cn].end[5] * 1000) {
        world.chars[cn].a_end = world.chars[cn].end[5] * 1000;
    }
    if (world.chars[cn].a_mana > world.chars[cn].mana[5] * 1000) {
        world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
    }

    if (oldlight != world.chars[cn].light && world.chars[cn].used == USE_ACTIVE && world.chars[cn].x > 0 &&
        world.chars[cn].x < MAPX && world.chars[cn].y > 0 && world.chars[cn].y < MAPY &&
        world.map[world.chars[cn].x + world.chars[cn].y * MAPX].ch == (unsigned int)cn) {
        do_add_light(world.chars[cn].x, world.chars[cn].y, world.chars[cn].light - oldlight);
    }

    game().profiler.stop(7, prof);
}

// note: this calculates ALL normal endurance/hp changes.
//       further, it is called ONLY from tick()
void do_regenerate(int cn)
{
    int n, in, nohp = 0, noend = 0, nomana = 0, old, hp = 0, mana = 0, uwater = 0, gothp = 0;
    int moonmult = 20;
    unsigned long long prof;

    // !!!!!        if ((world.chars[cn].flags&CF_STONED) && !(world.chars[cn].flags&CF_PLAYER)) world.chars[cn].flags&=~CF_STONED;

    if (world.chars[cn].flags & CF_STONED) {
        return;
    }

    prof = game().profiler.start();

    if (((world.globals->flags & GF_MAYHEM) || world.globals->newmoon) && (world.chars[cn].flags & (CF_PLAYER))) {
        moonmult = 10;
    }
    if (world.globals->fullmoon && (world.chars[cn].flags & (CF_PLAYER))) {
        moonmult = 40;
    }

    if (world.chars[cn].flags & CF_NOHPREG) {
        nohp = 1;
    }
    if (world.chars[cn].flags & CF_NOENDREG) {
        noend = 1;
    }
    if (world.chars[cn].flags & CF_NOMANAREG) {
        nomana = 1;
    }

    if (world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_UWATER) {
        uwater = 1;
    }

    if (!world.chars[cn].stunned) {
        switch (ch_base_status(world.chars[cn].status)) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            if (!noend) {
                world.chars[cn].a_end += moonmult * 4;

                if (!noend && world.chars[cn].skill[SK_REST][0]) {
                    world.chars[cn].a_end += world.chars[cn].skill[SK_REST][5] * moonmult / 30;
                }
            }

            if (!nohp) {
                hp = 1;

                world.chars[cn].a_hp += moonmult * 2;
                gothp += moonmult;

                if (world.chars[cn].skill[SK_REGEN][0]) {
                    world.chars[cn].a_hp += world.chars[cn].skill[SK_REGEN][5] * moonmult / 30;
                    gothp += world.chars[cn].skill[SK_REGEN][5] * moonmult / 30;
                }
            }

            if (!nomana && world.chars[cn].skill[SK_MEDIT][0]) {
                mana = 1;
                world.chars[cn].a_mana += moonmult;
                world.chars[cn].a_mana += world.chars[cn].skill[SK_MEDIT][5] * moonmult / 30;
            }
            break;

        case 16:
        case 24:
        case 32:
        case 40:
        case 48:
        case 60:
        case 72:
        case 84:
        case 96:
        case 100:
        case 104:
        case 108:
        case 112:
        case 116:
        case 120:
        case 124:
        case 128:
        case 132:
        case 136:
        case 140:
        case 144:
        case 148:
        case 152:
            if (world.chars[cn].mode == 2) {
                world.chars[cn].a_end -= 25;
            } else if (world.chars[cn].mode == 0) {
                if (!noend) {
                    world.chars[cn].a_end += 25;
                }
            }
            break;

        case 160:
        case 168:
        case 176:
        case 184:
            if (world.chars[cn].status2 == 0 || world.chars[cn].status2 == 5 || world.chars[cn].status2 == 6) // attack
            {
                if (world.chars[cn].mode == 1) {
                    world.chars[cn].a_end -= 12;
                } else if (world.chars[cn].mode == 2) {
                    world.chars[cn].a_end -= 50;
                }
            } else // misc
            {
                if (world.chars[cn].mode == 2) {
                    world.chars[cn].a_end -= 25;
                } else if (world.chars[cn].mode == 0) {
                    if (!noend) {
                        world.chars[cn].a_end += 25;
                    }
                }
            }
            break;
        default:
            fprintf(stderr, "do_regenerate(): unknown ch_base_status %d.\n", ch_base_status(world.chars[cn].status));
            break;
        }
    }

    if (world.chars[cn].flags & CF_UNDEAD) {
        world.chars[cn].a_hp += 650;
        hp = 1;
        gothp += 650;
    }

    if ((in = world.chars[cn].worn[WN_NECK]) && world.items[in].temp == IT_ANKHAMULET) // amulet of ankh
    {
        if (world.chars[cn].skill[SK_REGEN][0]) {
            world.chars[cn].a_hp += world.chars[cn].skill[SK_REGEN][5] * moonmult / 60;
        }
        if (world.chars[cn].skill[SK_REST][0]) {
            world.chars[cn].a_end += world.chars[cn].skill[SK_REST][5] * moonmult / 60;
        }
        if (world.chars[cn].skill[SK_MEDIT][0]) {
            world.chars[cn].a_mana += world.chars[cn].skill[SK_MEDIT][5] * moonmult / 60;
        }
    }

    // force to sane values
    if (world.chars[cn].a_hp > world.chars[cn].hp[5] * 1000) {
        world.chars[cn].a_hp = world.chars[cn].hp[5] * 1000;
    }
    if (world.chars[cn].a_end > world.chars[cn].end[5] * 1000) {
        world.chars[cn].a_end = world.chars[cn].end[5] * 1000;
    }
    if (world.chars[cn].a_mana > world.chars[cn].mana[5] * 1000) {
        world.chars[cn].a_mana = world.chars[cn].mana[5] * 1000;
    }

    if (hp && world.chars[cn].a_hp < world.chars[cn].hp[5] * 900) {
        world.chars[cn].data[CHD_AWAKE] = TICKS * 60;
    }
    if (mana && world.chars[cn].a_mana < world.chars[cn].mana[5] * 900) {
        world.chars[cn].data[CHD_AWAKE] = TICKS * 60;
    }

    if (world.chars[cn].a_end < 1500 && world.chars[cn].mode != 0) {
        world.chars[cn].mode = 0;
        do_update_char(cn);
        do_char_log(cn, 0, "You're exhausted.\n");
    }

    if (world.chars[cn].escape_timer > 0) {
        world.chars[cn].escape_timer--;
    }

    // spell effects
    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n]) != 0) {
            //                      world.chars[cn].data[CHD_AWAKE]=TICKS*60;
            if (world.items[in].flags & IF_PERMSPELL) {
                if (world.items[in].hp[0] != -1) {
                    world.chars[cn].a_hp += world.items[in].hp[0];
                }
                if (world.items[in].end[0] != -1) {
                    world.chars[cn].a_end += world.items[in].end[0];
                }
                if (world.items[in].mana[0] != -1) {
                    world.chars[cn].a_mana += world.items[in].mana[0];
                }
                if (world.chars[cn].a_hp < 500) {
                    chlog(cn, "killed by spell: %s", world.items[in].name);
                    do_char_log(cn, 0, "The %s killed you!\n", world.items[in].name);
                    do_area_log(cn, 0, world.chars[cn].x, world.chars[cn].y, 0, "The %s killed %s.\n",
                                world.items[in].name, world.chars[cn].reference);
                    do_char_killed(0, cn);
                    return;
                }
                if (world.chars[cn].a_end < 500) {
                    world.chars[cn].a_end = 500;
                    world.items[in].active = 0;
                    chlog(cn, "%s ran out due to lack of endurance", world.items[in].name);
                }
                if (world.chars[cn].a_mana < 500) {
                    world.chars[cn].a_mana = 500;
                    world.items[in].active = 0;
                    chlog(cn, "%s ran out due to lack of mana", world.items[in].name);
                }
            } else {
                world.items[in].active--;
                if (world.items[in].active == TICKS * 30) {
                    if (world.chars[cn].flags & (CF_PLAYER | CF_USURP)) {
                        do_char_log(cn, 0, "%s is about to run out.\n", world.items[in].name);
                    } else {
                        int co;

                        if (world.chars[cn].temp == CT_COMPANION && (co = world.chars[cn].data[CHD_MASTER]) &&
                            IS_SANEPLAYER(co) &&
                            (world.items[in].temp == SK_BLESS || world.items[in].temp == SK_PROTECT ||
                             world.items[in].temp == SK_ENHANCE)) {
                            do_sayx(cn, "My spell %s is running out, %s.", world.items[in].name, world.chars[co].name);
                        }
                    }
                }
            }

            if (world.items[in].temp == IT_BLUEPILL) {
                uwater = 0;
            }

            if (world.items[in].temp == SK_MSHIELD) {
                old = world.items[in].armor[1];
                world.items[in].armor[1] = world.items[in].active / 1024 + 1;
                world.items[in].power = world.items[in].active / 256;
                if (old != world.items[in].armor[1]) {
                    do_update_char(cn);
                }
            }

            if (!world.items[in].active) {
                if (world.items[in].temp == SK_RECALL && world.chars[cn].used == USE_ACTIVE) {
                    int xo, yo;

                    xo = world.chars[cn].x;
                    yo = world.chars[cn].y;

                    if (god_transfer_char(cn, world.items[in].data[IDD_RECALL_X], world.items[in].data[IDD_RECALL_Y])) {
                        if (!(world.chars[cn].flags & CF_INVISIBLE)) {
                            fx_add_effect(FX_TELEPORTMIST, 0, xo, yo, 0);
                            fx_add_effect(FX_TELEPORTMIST, 0, world.chars[cn].x, world.chars[cn].y, 0);
                        }
                    }
                    world.chars[cn].status = 0;
                    world.chars[cn].attack_cn = 0;
                    world.chars[cn].skill_nr = 0;
                    world.chars[cn].goto_x = 0;
                    world.chars[cn].use_nr = 0;
                    world.chars[cn].misc_action = 0;
                    world.chars[cn].dir = DX_DOWN;

                } else {
                    do_char_log(cn, 0, "%s ran out.\n", world.items[in].name);
                }
                world.items[in].used = USE_EMPTY;
                world.chars[cn].spell[n] = 0;
                do_update_char(cn);
            }
        }
    }

    if (uwater && (world.chars[cn].flags & (CF_PLAYER))) {
        world.chars[cn].a_hp -= 250 + gothp;
        if (world.chars[cn].a_hp < 500) {
            do_char_killed(0, cn);
        }
    }

    // item tear and wear
    if (world.chars[cn].used == USE_ACTIVE && (world.chars[cn].flags & (CF_PLAYER))) {
        char_item_expire(cn);
    }

    game().profiler.stop(8, prof);
}

int attrib_needed(int v, int diff)
{
    return v * v * v * diff / 20;
}

int hp_needed(int v, int diff)
{
    return v * diff;
}

int end_needed(int v, int diff)
{
    return v * diff / 2;
}

int mana_needed(int v, int diff)
{
    return v * diff;
}

int skill_needed(int v, int diff)
{
    return max(v, v * v * v * diff / 40);
}

int do_raise_attrib(int cn, int nr)
{
    int p, v;

    v = world.chars[cn].attrib[nr][0];

    if (!v || v >= world.chars[cn].attrib[nr][2]) {
        return 0;
    }

    p = attrib_needed(v, world.chars[cn].attrib[nr][3]);

    if (p > world.chars[cn].points) {
        return 0;
    }

    world.chars[cn].points -= p;
    world.chars[cn].attrib[nr][0]++;

    do_update_char(cn);
    return 1;
}

int do_raise_hp(int cn)
{
    int p, v;

    v = world.chars[cn].hp[0];

    if (!v || v >= world.chars[cn].hp[2]) {
        return 0;
    }

    p = hp_needed(v, world.chars[cn].hp[3]);
    if (p > world.chars[cn].points) {
        return 0;
    }

    world.chars[cn].points -= p;
    world.chars[cn].hp[0]++;

    do_update_char(cn);
    return 1;
}

int do_lower_hp(int cn)
{
    int p, v;

    if (world.chars[cn].hp[0] < 11) {
        return 0;
    }

    world.chars[cn].hp[0]--;

    v = world.chars[cn].hp[0];

    p = hp_needed(v, world.chars[cn].hp[3]);

    world.chars[cn].points_tot -= p;

    do_update_char(cn);
    return 1;
}

int do_lower_mana(int cn)
{
    int p, v;

    if (world.chars[cn].mana[0] < 11) {
        return 0;
    }

    world.chars[cn].mana[0]--;

    v = world.chars[cn].mana[0];

    p = mana_needed(v, world.chars[cn].mana[3]);

    world.chars[cn].points_tot -= p;

    do_update_char(cn);
    return 1;
}

int do_raise_end(int cn)
{
    int p, v;

    v = world.chars[cn].end[0];

    if (!v || v >= world.chars[cn].end[2]) {
        return 0;
    }

    p = end_needed(v, world.chars[cn].end[3]);
    if (p > world.chars[cn].points) {
        return 0;
    }

    world.chars[cn].points -= p;
    world.chars[cn].end[0]++;

    do_update_char(cn);
    return 1;
}

int do_raise_mana(int cn)
{
    int p, v;

    v = world.chars[cn].mana[0];

    if (!v || v >= world.chars[cn].mana[2]) {
        return 0;
    }

    p = mana_needed(v, world.chars[cn].mana[3]);
    if (p > world.chars[cn].points) {
        return 0;
    }

    world.chars[cn].points -= p;
    world.chars[cn].mana[0]++;

    do_update_char(cn);
    return 1;
}

int do_raise_skill(int cn, int nr)
{
    int p, v;

    v = world.chars[cn].skill[nr][0];

    if (!v || v >= world.chars[cn].skill[nr][2]) {
        return 0;
    }

    p = skill_needed(v, world.chars[cn].skill[nr][3]);

    if (p > world.chars[cn].points) {
        return 0;
    }

    world.chars[cn].points -= p;
    world.chars[cn].skill[nr][0]++;

    do_update_char(cn);
    return 1;
}

int do_item_value(int in)
{
    if (in < 1 || in >= MAXITEM) {
        return 0;
    }
    return world.items[in].value;
}

void do_look_item(int cn, int in)
{
    int n, in2, flag = 0, act;

    if (world.items[in].active) {
        act = 1;
    } else {
        act = 0;
    }

    for (n = 0; n < 40; n++) {
        if (world.chars[cn].item[n] == (unsigned int)in) {
            flag = 1;
            break;
        }
    }
    for (n = 0; n < 20 && !flag; n++) {
        if (world.chars[cn].worn[n] == (unsigned int)in) {
            flag = 1;
            break;
        }
    }
    if (!flag && !do_char_can_see_item(cn, in)) {
        return;
    }

    if (world.items[in].flags & IF_LOOKSPECIAL) {
        look_driver(cn, in);
    } else {
        do_char_log(cn, 1, "%s\n", world.items[in].description);
        if (world.items[in].max_age[act] || world.items[in].max_damage) {
            if (world.items[in].damage_state == 0) {
                do_char_log(cn, 1, "It's in perfect condition.\n");
            } else if (world.items[in].damage_state == 1) {
                do_char_log(cn, 1, "It's showing signs of age.\n");
            } else if (world.items[in].damage_state == 2) {
                do_char_log(cn, 1, "It's fairly old.\n");
            } else if (world.items[in].damage_state == 3) {
                do_char_log(cn, 1, "It is old.\n");
            } else if (world.items[in].damage_state == 4) {
                do_char_log(cn, 0, "It is very old and battered.\n");
            }
        }
        if (IS_BUILDING(cn)) {
            do_char_log(cn, 1, "Temp: %d, Sprite: %d,%d.\n", world.items[in].temp, world.items[in].sprite[0],
                        world.items[in].sprite[1]);
            do_char_log(cn, 1, "In-Active Age %d of %d.\n", world.items[in].current_age[0], world.items[in].max_age[0]);
            do_char_log(cn, 1, "Active Age %d of %d.\n", world.items[in].current_age[1], world.items[in].max_age[1]);
            do_char_log(cn, 1, "Damage %d of %d.\n", world.items[in].current_damage, world.items[in].max_damage);
            do_char_log(cn, 1, "Active %d of %d.\n", world.items[in].active, world.items[in].duration);
            do_char_log(cn, 1, "Driver=%d [%d,%d,%d,%d,%d,%d,%d,%d,%d,%d].\n", world.items[in].driver,
                        world.items[in].data[0], world.items[in].data[1], world.items[in].data[2],
                        world.items[in].data[3], world.items[in].data[4], world.items[in].data[5],
                        world.items[in].data[6], world.items[in].data[7], world.items[in].data[8],
                        world.items[in].data[9]);
        }

        if (world.chars[cn].flags & CF_GOD) {
            do_char_log(cn, 2, "ID=%d, Temp=%d, Value: %dG %dS.\n", in, world.items[in].temp,
                        world.items[in].value / 100, world.items[in].value % 100);
            do_char_log(cn, 2, "active=%d, sprite=%d/%d\n", world.items[in].active, world.items[in].sprite[0],
                        world.items[in].sprite[1]);
            do_char_log(cn, 2, "max_age=%d/%d, current_age=%d/%d\n", world.items[in].max_age[0],
                        world.items[in].max_age[1], world.items[in].current_age[0], world.items[in].current_age[1]);
            do_char_log(cn, 2, "max_damage=%d, current_damage=%d\n", world.items[in].max_damage,
                        world.items[in].current_damage);
        }

        in2 = world.chars[cn].citem;
        /* CS, 000208: Check for sane item */
        if (IS_SANEITEM(in2)) {
            do_char_log(cn, 1, " \n");
            do_char_log(cn, 1, "You compare it with a %s:\n", world.items[in2].name);
            if (world.items[in].weapon[0] > world.items[in2].weapon[0]) {
                do_char_log(cn, 1, "A %s is the better weapon.\n", world.items[in].name);
            } else if (world.items[in].weapon[0] < world.items[in2].weapon[0]) {
                do_char_log(cn, 1, "A %s is the better weapon.\n", world.items[in2].name);
            } else {
                do_char_log(cn, 1, "No difference as a weapon.\n");
            }

            if (world.items[in].armor[0] > world.items[in2].armor[0]) {
                do_char_log(cn, 1, "A %s is the better armor.\n", world.items[in].name);
            } else if (world.items[in].armor[0] < world.items[in2].armor[0]) {
                do_char_log(cn, 1, "A %s is the better armor.\n", world.items[in2].name);
            } else {
                do_char_log(cn, 1, "No difference as armor.\n");
            }
        } else {
            if (world.items[in].flags & IF_IDENTIFIED) {
                item_info(cn, in, 1);
            }
        }
        // Remote scan of tombstones
        if (world.items[in].temp == IT_TOMBSTONE && world.items[in].data[IDD_TOMB_BODY]) {
            do_ransack_corpse(cn, world.items[in].data[IDD_TOMB_BODY], "In the tombstone you notice %s!\n");
        }
        if (world.items[in].driver == IDR_EXPLORERPOINT) {
            int percent;

            percent = min(100u, 100 * (world.chars[cn].points_tot / 10) / (world.items[in].data[IDD_EXPLORE_EXP] + 1));

            if (percent < 50) {
                do_char_log(cn, 2, "You sense that it's too early in your career to touch this pole.\n");
            } else if (percent < 70) {
                do_char_log(cn, 2, "You sense that it's a bit early in your career to touch this pole.\n");
            }
        }
    }
}

int barter(int cn, int opr, int flag) // flag=1 merchant is selling, flag=0 merchant is buying
{
    int pr;

    if (flag) {
        pr = opr * 4 - (opr * world.chars[cn].skill[SK_BARTER][5]) / 50;
        if (pr < opr) {
            pr = opr;
        }
    } else {
        pr = opr / 4 + (opr * world.chars[cn].skill[SK_BARTER][5]) / 200;
        if (pr > opr) {
            pr = opr;
        }
    }

    return pr;
}

void do_shop_char(int cn, int co, int nr)
{
    int in, pr, in2, flag = 0, tmp;

    if (co <= 0 || co >= MAXCHARS || nr < 0 || nr >= 124) {
        return;
    }
    if (!(world.chars[co].flags & CF_MERCHANT) && !(world.chars[co].flags & CF_BODY)) {
        return;
    }
    if (!(world.chars[co].flags & CF_BODY) && !do_char_can_see(cn, co)) {
        return;
    }
    if ((world.chars[co].flags & CF_BODY) &&
        abs(world.chars[cn].x - world.chars[co].x) + abs(world.chars[cn].y - world.chars[co].y) > 1) {
        return;
    }

    if ((in = world.chars[cn].citem) != 0 && (world.chars[co].flags & CF_MERCHANT)) {
        if (in & 0x80000000) {
            do_char_log(cn, 0, "You want to sell money? Weird!\n");
            return;
        }

        in2 = world.chars[co].data[0];
        if ((world.items[in].flags & IF_ARMOR) && (world.item_templates[in2].flags & IF_ARMOR)) {
            flag = 1;
        }
        if ((world.items[in].flags & IF_WEAPON) && (world.item_templates[in2].flags & IF_WEAPON)) {
            flag = 1;
        }
        if ((world.items[in].flags & IF_MAGIC) && (world.item_templates[in2].flags & IF_MAGIC)) {
            flag = 1;
        }
        if ((world.items[in].flags & IF_MISC) && (world.item_templates[in2].flags & IF_MISC)) {
            flag = 1;
        }
        if (!flag) {
            do_char_log(cn, 0, "%s doesn't buy those.\n", world.chars[co].name);
            return;
        }
        pr = barter(cn, do_item_value(in), 0);

        if (world.chars[co].gold < pr) {
            do_char_log(cn, 0, "%s cannot afford that.\n", world.chars[co].reference);
            return;
        }
        world.chars[cn].citem = 0;

        world.chars[cn].gold += pr;

        god_give_char(in, co);
        chlog(cn, "Sold %s", world.items[in].name);
        do_char_log(cn, 1, "You sold a %s for %dG %dS.\n", world.items[in].reference, pr / 100, pr % 100);

        tmp = world.items[in].temp;
        if (tmp > 0 && tmp < MAXTITEM) {
            world.item_templates[tmp].t_sold++;
        }
    } else {
        if (nr < 62) {
            if (nr < 40) {
                if ((in = world.chars[co].item[nr]) != 0) {
                    if (world.chars[co].flags & CF_MERCHANT) {
                        pr = barter(cn, do_item_value(in), 1);
                        if (world.chars[cn].gold < pr) {
                            do_char_log(cn, 0, "You cannot afford that.\n");
                            return;
                        }
                    } else {
                        pr = 0;
                    }
                    god_take_from_char(in, co);
                    if (god_give_char(in, cn)) {
                        if (world.chars[co].flags & CF_MERCHANT) {
                            world.chars[cn].gold -= pr;

                            chlog(cn, "Bought %s", world.items[in].name);
                            do_char_log(cn, 1, "You bought a %s for %dG %dS.\n", world.items[in].reference, pr / 100,
                                        pr % 100);

                            tmp = world.items[in].temp;
                            if (tmp > 0 && tmp < MAXTITEM) {
                                world.item_templates[tmp].t_bought++;
                            }
                        } else {
                            chlog(cn, "Took %s", world.items[in].name);
                            do_char_log(cn, 1, "You took a %s.\n", world.items[in].reference);
                        }
                    } else {
                        god_give_char(in, co);
                        if (world.chars[co].flags & CF_MERCHANT) {
                            do_char_log(cn, 0, "You cannot buy the %s because your inventory is full.\n",
                                        world.items[in].reference);
                        } else {
                            do_char_log(cn, 0, "You cannot take the %s because your inventory is full.\n",
                                        world.items[in].reference);
                        }
                    }
                }
            } else if (nr < 60) {
                if ((world.chars[co].flags & CF_BODY) && (in = world.chars[co].worn[nr - 40]) != 0) {
                    god_take_from_char(in, co);
                    if (god_give_char(in, cn)) {
                        chlog(cn, "Took %s", world.items[in].name);
                        do_char_log(cn, 1, "You took a %s.\n", world.items[in].reference);
                    } else {
                        god_give_char(in, co);
                        do_char_log(cn, 0, "You cannot take the %s because your inventory is full.\n",
                                    world.items[in].reference);
                    }
                }
            } else if (nr == 60) {
                if ((world.chars[co].flags & CF_BODY) && (in = world.chars[co].citem) != 0) {
                    god_take_from_char(in, co);
                    if (god_give_char(in, cn)) {
                        chlog(cn, "Took %s", world.items[in].name);
                        do_char_log(cn, 1, "You took a %s.\n", world.items[in].reference);
                    } else {
                        god_give_char(in, co);
                        do_char_log(cn, 0, "You cannot take the %s because your inventory is full.\n",
                                    world.items[in].reference);
                    }
                }
            } else {
                if ((world.chars[co].flags & CF_BODY) && world.chars[co].gold) {
                    world.chars[cn].gold += world.chars[co].gold;
                    chlog(cn, "Took %dG %dS", world.chars[co].gold / 100, world.chars[co].gold % 100);
                    do_char_log(cn, 1, "You took %dG %dS.\n", world.chars[co].gold / 100, world.chars[co].gold % 100);
                    world.chars[co].gold = 0;
                }
            }
        } else {
            nr -= 62;

            if (nr < 40) {
                if ((in = world.chars[co].item[nr]) != 0) {
                    do_char_log(cn, 1, "%s:\n", world.items[in].name);
                    do_char_log(cn, 1, "%s\n", world.items[in].description);
                }
            } else if (nr < 61) {
                if ((world.chars[co].flags & CF_BODY) && (in = world.chars[co].worn[nr - 40]) != 0) {
                    do_char_log(cn, 1, "%s:\n", world.items[in].name);
                    do_char_log(cn, 1, "%s\n", world.items[in].description);
                }
            } else {
                if ((world.chars[co].flags & CF_BODY) && (in = world.chars[co].citem) != 0) {
                    do_char_log(cn, 1, "%s:\n", world.items[in].name);
                    do_char_log(cn, 1, "%s\n", world.items[in].description);
                }
            }
        }
    }
    if (world.chars[co].flags & CF_MERCHANT) {
        update_shop(co);
    }
    do_look_char(cn, co, 0, 0, 1);
}

int do_depot_cost(int in)
{
    int cost;

    cost = 1;
    cost += world.items[in].value / 1600;
    cost += (world.items[in].power * world.items[in].power * world.items[in].power) / 16000;

    if (world.items[in].flags & IF_LABYDESTROY) {
        cost += 20000;
    }

    return cost;
}

int do_add_depot(int cn, int in)
{
    int n;

    for (n = 0; n < 62; n++) {
        if (!world.chars[cn].depot[n]) {
            break;
        }
    }

    if (n == 62) {
        return 0;
    }

    world.chars[cn].depot[n] = in;
    do_update_char(cn);

    return 1;
}

void do_pay_depot(int cn)
{
    int c, in, n, lv, ln, tmp;

    while (1) {
        c = get_depot_cost(cn);

        if (c > world.chars[cn].data[CHD_BANK]) {
            lv = 99999999;
            ln = -1;
            for (n = 0; n < 62; n++) {
                if ((in = world.chars[cn].depot[n]) != 0) {
                    tmp = do_item_value(in);
                    if (tmp < lv) {
                        lv = tmp;
                        ln = n;
                    }
                }
            }
            if (ln == -1) {
                chlog(cn, "PANIC: depot forced sale failed!");
                return;
            }
            world.chars[cn].data[CHD_BANK] += lv / 2;
            in = world.chars[cn].depot[ln];
            world.items[in].used = USE_EMPTY;
            world.chars[cn].depot[ln] = 0;
            world.chars[cn].depot_sold++;
            chlog(cn, "Bank sold %s for %dG %dS to pay for depot (slot %d)", world.items[in].name, (lv / 2) / 100,
                  (lv / 2) % 100, ln);
        } else {
            world.chars[cn].data[CHD_BANK] -= c;
            world.chars[cn].depot_cost += c;
            break;
        }
    }
}

void do_depot_char(int cn, int co, int nr)
{
    int in, pr = 0;

    if (co <= 0 || co >= MAXCHARS || nr < 0 || nr >= 124) {
        return;
    }
    if (cn != co) {
        return;
    }

    if (!(world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_BANK) &&
        !(world.chars[cn].flags & CF_GOD)) {
        do_char_log(cn, 0, "You cannot access your depot outside a bank.\n");
        return;
    }

    if ((in = world.chars[cn].citem) != 0) {
        if (in & 0x80000000) {
            do_char_log(cn, 0, "Use #deposit to put money in the bank!\n");
            return;
        }

        if (!do_maygive(cn, 0, in) || (world.items[in].flags & IF_NODEPOT)) {
            do_char_log(cn, 0, "You are not allowed to do that!\n");
            return;
        }

        pr = do_depot_cost(in);

        if (do_add_depot(co, in)) {
            world.chars[cn].citem = 0;
            do_char_log(cn, 1, "You deposited %s. The rent is %dG %dS per Astonian day or %dG %dS per Earth day.\n",
                        world.items[in].reference, pr / 100, pr % 100, (pr * 18) / 100, (pr * 18) % 100);
            chlog(cn, "Deposited %s", world.items[in].name);
        }
    } else {
        if (nr < 62) {
            if ((in = world.chars[co].depot[nr]) != 0) {
                if (god_give_char(in, cn)) {
                    world.chars[co].depot[nr] = 0;
                    do_char_log(cn, 1, "You took the %s from your depot.\n", world.items[in].reference);
                    chlog(cn, "Took %s from depot", world.items[in].name);
                } else {
                    do_char_log(cn, 0, "You cannot take the %s because your inventory is full.\n",
                                world.items[in].reference);
                }
            }

        } else {
            nr -= 62;

            if ((in = world.chars[co].depot[nr]) != 0) {
                do_char_log(cn, 1, "%s:\n", world.items[in].name);
                do_char_log(cn, 1, "%s\n", world.items[in].description);
            }
        }
    }
}

void do_look_char(int cn, int co, int godflag, int autoflag, int lootflag)
{
    int p, n, nr, hp_diff = 0, end_diff = 0, mana_diff = 0, in, pr, spr, m;
    char buf[16] = {};
    const char *killer;

    if (co <= 0 || co >= MAXCHARS) {
        return;
    }

    if ((world.chars[co].flags & CF_BODY) &&
        abs(world.chars[cn].x - world.chars[co].x) + abs(world.chars[cn].y - world.chars[co].y) > 1) {
        return;
    }
    if ((world.chars[co].flags & CF_BODY) && !lootflag) {
        return;
    }

    if (godflag || (world.chars[co].flags & CF_BODY)) {
        p = 1;
    } else {
        p = do_char_can_see(cn, co);
    }
    if (!p) {
        return;
    }

    if (!autoflag && !(world.chars[co].flags & CF_MERCHANT) && !(world.chars[co].flags & CF_BODY)) {
        if ((world.chars[cn].flags & CF_PLAYER) && !autoflag) {
            world.chars[cn].data[CHD_SAYCOUNT] += CNTSAY;
            if (world.chars[cn].data[CHD_SAYCOUNT] > MAXSAY) {
                do_char_log(cn, 0, "Oops, you're a bit too fast for me!\n");
                return;
            }
        }

        if (world.chars[co].description[0]) {
            do_char_log(cn, 1, "%s\n", world.chars[co].description);
        } else {
            do_char_log(cn, 1, "You see %s.\n", world.chars[co].reference);
        }

        if (IS_PLAYER(co) && world.chars[co].data[CHD_AFK]) {
            if (world.chars[co].text[0][0]) {
                do_char_log(cn, 0, "%s is away from keyboard; Message:\n", world.chars[co].name);
                do_char_log(cn, 3, "  \"%s\"\n", world.chars[co].text[0]);
            } else {
                do_char_log(cn, 0, "%s is away from keyboard.\n", world.chars[co].name);
            }
        }

        if ((world.chars[co].flags & (CF_PLAYER)) && (world.chars[co].kindred & KIN_PURPLE)) {
            do_char_log(cn, 0, "%s is a follower of the Purple One.\n", world.chars[co].reference);
        }

        if (!godflag && cn != co && (world.chars[cn].flags & (CF_PLAYER)) && !(world.chars[cn].flags & CF_INVISIBLE) &&
            !(world.chars[cn].flags & CF_SHUTUP)) {
            do_char_log(co, 1, "%s looks at you.\n", world.chars[cn].name);
        }

        if ((world.chars[co].flags & (CF_PLAYER)) && world.chars[co].data[CHD_DEATHS] &&
            !(world.chars[co].flags & CF_GOD)) {
            if (!world.chars[co].data[CHD_KILLEDBY]) {
                killer = "unknown causes";
            } else if (world.chars[co].data[CHD_KILLEDBY] >= MAXCHARS) {
                killer = world.chars[world.chars[co].data[CHD_KILLEDBY] & 0xffff].reference;
            } else {
                killer = world.char_templates[world.chars[co].data[CHD_KILLEDBY]].reference;
            }

            do_char_log(cn, 1, "%s died %d times, the last time on the day %d of the year %d, killed by %s %s.\n",
                        world.chars[co].reference, world.chars[co].data[CHD_DEATHS],
                        world.chars[co].data[CHD_DEATHDATE] % 300, world.chars[co].data[CHD_DEATHDATE] / 300, killer,
                        get_area_m(world.chars[co].data[CHD_DEATHAREA] % MAPX,
                                   world.chars[co].data[CHD_DEATHAREA] / MAPX, 1));
        }

        if ((world.chars[co].flags & (CF_PLAYER)) && world.chars[co].data[CHD_SAVED] &&
            !(world.chars[co].flags & CF_GOD)) {
            do_char_log(cn, 1, "%s was saved from death %d times.\n", world.chars[co].reference,
                        world.chars[co].data[CHD_SAVED]);
        }

        if ((world.chars[co].flags & (CF_PLAYER)) && (world.chars[co].flags & (CF_POH))) {
            if (world.chars[co].flags & CF_POH_LEADER) {
                do_char_log(cn, 0, "%s is a Leader among the Purples of Honor.\n", world.chars[co].reference);
            } else {
                do_char_log(cn, 0, "%s is a Purple of Honor.\n", world.chars[co].reference);
            }
        }

        if (world.chars[co].text[3][0] && (world.chars[co].flags & CF_PLAYER)) {
            do_char_log(cn, 0, "%s\n", world.chars[co].text[3]);
        }
    }

    nr = world.chars[cn].player;

    buf[0] = SV_LOOK1;
    if (p <= 75) {
        put_u16(buf + 1, world.chars[co].worn[WN_HEAD] ? world.items[world.chars[co].worn[WN_HEAD]].sprite[0] : 0);
        put_u16(buf + 3, world.chars[co].worn[WN_BODY] ? world.items[world.chars[co].worn[WN_BODY]].sprite[0] : 0);
        put_u16(buf + 5, world.chars[co].worn[WN_ARMS] ? world.items[world.chars[co].worn[WN_ARMS]].sprite[0] : 0);
        put_u16(buf + 7, world.chars[co].worn[WN_LEGS] ? world.items[world.chars[co].worn[WN_LEGS]].sprite[0] : 0);
        put_u16(buf + 9, world.chars[co].worn[WN_FEET] ? world.items[world.chars[co].worn[WN_FEET]].sprite[0] : 0);
        put_u16(buf + 11, world.chars[co].worn[WN_LHAND] ? world.items[world.chars[co].worn[WN_LHAND]].sprite[0] : 0);
        put_u16(buf + 13, world.chars[co].worn[WN_RHAND] ? world.items[world.chars[co].worn[WN_RHAND]].sprite[0] : 0);
        put_u8(buf + 15, autoflag);
    } else {
        put_u16(buf + 1, 35);
        put_u16(buf + 3, 35);
        put_u16(buf + 5, 35);
        put_u16(buf + 7, 35);
        put_u16(buf + 9, 35);
        put_u16(buf + 11, 35);
        put_u16(buf + 13, 35);
        put_u8(buf + 15, autoflag);
    }
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK2;

    if (p <= 75) {
        put_u16(buf + 1, world.chars[co].worn[WN_CLOAK] ? world.items[world.chars[co].worn[WN_CLOAK]].sprite[0] : 0);
        put_u16(buf + 13, world.chars[co].worn[WN_LRING] ? world.items[world.chars[co].worn[WN_LRING]].sprite[0] : 0);
    } else {
        put_u16(buf + 1, 35);
        put_u16(buf + 13, 35);
    }

    put_u16(buf + 3, world.chars[co].sprite);
    put_u32(buf + 5, world.chars[co].points_tot);
    if (p > 75) {
        hp_diff = world.chars[co].hp[5] / 2 - RANDOM(world.chars[co].hp[5] + 1);
        end_diff = world.chars[co].end[5] / 2 - RANDOM(world.chars[co].end[5] + 1);
        mana_diff = world.chars[co].mana[5] / 2 - RANDOM(world.chars[co].mana[5] + 1);
    }
    put_u32(buf + 9, world.chars[co].hp[5] + hp_diff);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK3;
    put_u16(buf + 1, world.chars[co].end[5] + end_diff);
    put_u16(buf + 3, (world.chars[co].a_hp + 500) / 1000 + hp_diff);
    put_u16(buf + 5, (world.chars[co].a_end + 500) / 1000 + end_diff);
    put_u16(buf + 7, co);
    put_u16(buf + 9, (unsigned short)char_id(co));
    put_u16(buf + 11, world.chars[co].mana[5] + mana_diff);
    put_u16(buf + 13, (world.chars[co].a_mana + 500) / 1000 + mana_diff);

    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK4;
    if (p <= 75) {
        put_u16(buf + 1, world.chars[co].worn[WN_NECK] ? world.items[world.chars[co].worn[WN_NECK]].sprite[0] : 0);
        put_u16(buf + 3, world.chars[co].worn[WN_BELT] ? world.items[world.chars[co].worn[WN_BELT]].sprite[0] : 0);
        put_u16(buf + 10, world.chars[co].worn[WN_RRING] ? world.items[world.chars[co].worn[WN_RRING]].sprite[0] : 0);
        put_u16(buf + 12, world.chars[co].worn[12] ? world.items[world.chars[co].worn[12]].sprite[0] : 0);
        put_u16(buf + 14, world.chars[co].worn[13] ? world.items[world.chars[co].worn[13]].sprite[0] : 0);
    } else {
        put_u16(buf + 1, 35);
        put_u16(buf + 3, 35);
        put_u16(buf + 10, 35);
        put_u16(buf + 12, 35);
        put_u16(buf + 14, 35);
    }
    if ((world.chars[co].flags & (CF_MERCHANT | CF_BODY)) && !autoflag) {
        put_u8(buf + 5, 1);
        if ((in = world.chars[cn].citem) != 0) {
            if (world.chars[co].flags & CF_MERCHANT) {
                pr = barter(cn, do_item_value(in), 0);
            } else {
                pr = 0;
            }
        } else {
            pr = 0;
        }
        put_u32(buf + 6, pr);
    } else {
        put_u8(buf + 5, 0);
    }

    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK5;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = world.chars[co].name[n];
    }
    xsend(nr, (unsigned char *)buf, 16);

    if ((world.chars[co].flags & (CF_MERCHANT | CF_BODY)) && !autoflag) {
        for (n = 0; n < 40; n += 2) {
            buf[0] = SV_LOOK6;
            buf[1] = n;
            for (m = n; m < min(40, n + 2); m++) {
                if ((in = world.chars[co].item[m]) != 0) {
                    spr = world.items[in].sprite[0];
                    if (world.chars[co].flags & CF_MERCHANT) {
                        pr = barter(cn, do_item_value(in), 1);
                    } else {
                        pr = 0;
                    }
                } else {
                    spr = pr = 0;
                }
                put_u16(buf + 2 + (m - n) * 6, spr);
                put_u32(buf + 4 + (m - n) * 6, pr);
            }
            xsend(nr, (unsigned char *)buf, 16);
        }

        for (n = 0; n < 20; n += 2) {
            buf[0] = SV_LOOK6;
            buf[1] = n + 40;
            for (m = n; m < min(20, n + 2); m++) {
                if ((in = world.chars[co].worn[m]) != 0 && (world.chars[co].flags & CF_BODY)) {
                    spr = world.items[in].sprite[0];
                    pr = 0;
                } else {
                    spr = pr = 0;
                }
                put_u16(buf + 2 + (m - n) * 6, spr);
                put_u32(buf + 4 + (m - n) * 6, pr);
            }
            xsend(nr, (unsigned char *)buf, 16);
        }

        buf[0] = SV_LOOK6;
        buf[1] = 60;
        if ((in = world.chars[co].citem) != 0 && (world.chars[co].flags & CF_BODY)) {
            spr = world.items[in].sprite[0];
            pr = 0;
        } else {
            spr = pr = 0;
        }
        put_u16(buf + 2 + 0 * 6, spr);
        put_u32(buf + 4 + 0 * 6, pr);

        if (world.chars[co].gold && (world.chars[co].flags & CF_BODY)) {
            if (world.chars[co].gold > 999999) {
                spr = 121;
            } else if (world.chars[co].gold > 99999) {
                spr = 120;
            } else if (world.chars[co].gold > 9999) {
                spr = 41;
            } else if (world.chars[co].gold > 999) {
                spr = 40;
            } else if (world.chars[co].gold > 99) {
                spr = 39;
            } else if (world.chars[co].gold > 9) {
                spr = 38;
            } else {
                spr = 37;
            }
            pr = 0;
        } else {
            spr = pr = 0;
        }
        put_u16(buf + 2 + 1 * 6, spr);
        put_u32(buf + 4 + 1 * 6, pr);
        xsend(nr, (unsigned char *)buf, 16);
    }

    if ((world.chars[cn].flags & (CF_GOD | CF_IMP | CF_USURP)) && !autoflag && !(world.chars[co].flags & CF_MERCHANT) &&
        !(world.chars[co].flags & CF_BODY) && !(world.chars[co].flags & CF_GOD)) {
        do_char_log(cn, 3, "This is char %d, created from template %d, pos %d,%d\n", co, world.chars[co].temp,
                    world.chars[co].x, world.chars[co].y);
        if (world.chars[co].flags & CF_GOLDEN) {
            do_char_log(cn, 3, "Golden List.\n");
        }
        if (world.chars[co].flags & CF_BLACK) {
            do_char_log(cn, 3, "Black List.\n");
        }
    }
}

void do_look_depot(int cn, int co)
{
    int n, nr, in, pr, spr, m;
    char buf[16] = {};

    if (co <= 0 || co >= MAXCHARS) {
        return;
    }
    if (cn != co) {
        return;
    }

    if (!(world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_BANK) &&
        !(world.chars[cn].flags & CF_GOD)) {
        do_char_log(cn, 0, "You cannot access your depot outside a bank.\n");
        return;
    }

    nr = world.chars[cn].player;

    buf[0] = SV_LOOK1;
    put_u16(buf + 1, 35);
    put_u16(buf + 3, 35);
    put_u16(buf + 5, 35);
    put_u16(buf + 7, 35);
    put_u16(buf + 9, 35);
    put_u16(buf + 11, 35);
    put_u16(buf + 13, 35);
    put_u8(buf + 15, 0);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK2;

    put_u16(buf + 1, 35);
    put_u16(buf + 13, 35);

    put_u16(buf + 3, world.chars[co].sprite);
    put_u32(buf + 5, world.chars[co].points_tot);

    put_u32(buf + 9, world.chars[co].hp[5]);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK3;
    put_u16(buf + 1, world.chars[co].end[5]);
    put_u16(buf + 3, (world.chars[co].a_hp + 500) / 1000);
    put_u16(buf + 5, (world.chars[co].a_end + 500) / 1000);
    put_u16(buf + 7, co | 0x8000);
    put_u16(buf + 9, (unsigned short)char_id(co));
    put_u16(buf + 11, world.chars[co].mana[5]);
    put_u16(buf + 13, (world.chars[co].a_mana + 500) / 1000);

    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK4;
    put_u16(buf + 1, 35);
    put_u16(buf + 3, 35);
    put_u16(buf + 10, 35);
    put_u16(buf + 12, 35);
    put_u16(buf + 14, 35);
    put_u8(buf + 5, 1);

    // CS, 000205: Check for sane item (not money)
    if (IS_SANEITEM(in = world.chars[cn].citem)) {
        pr = TICKS * do_depot_cost(in);
    } else {
        pr = 0;
    }

    put_u32(buf + 6, pr);
    xsend(nr, (unsigned char *)buf, 16);

    buf[0] = SV_LOOK5;
    for (n = 0; n < 15; n++) {
        buf[n + 1] = world.chars[co].name[n];
    }
    xsend(nr, (unsigned char *)buf, 16);

    for (n = 0; n < 62; n += 2) {
        buf[0] = SV_LOOK6;
        buf[1] = n;
        for (m = n; m < min(62, n + 2); m++) {
            if ((in = world.chars[co].depot[m]) != 0) {
                spr = world.items[in].sprite[0];
                pr = TICKS * do_depot_cost(in);
            } else {
                spr = pr = 0;
            }
            put_u16(buf + 2 + (m - n) * 6, spr);
            put_u32(buf + 4 + (m - n) * 6, pr);
        }
        xsend(nr, (unsigned char *)buf, 16);
    }
}

// DEBUG ADDED: JC 07/11/2001
void do_look_player_depot(int cn, char *cv)
{
    int in, m;
    int count = 0;

    int co = dbatoi(cv);
    if (!IS_SANECHAR(co)) {
        do_char_log(cn, 0, "Bad character: %s!\n", cv);
        return;
    }
    do_char_log(cn, 1, "Depot contents for : %s\n", world.chars[co].name);
    do_char_log(cn, 1, "-----------------------------------\n");

    for (m = 0; m < 62; m++) {
        if ((in = world.chars[co].depot[m]) != 0) {
            do_char_log(cn, 1, "%6d: %s\n", in, world.items[in].name);
            count++;
        }
    }

    do_char_log(cn, 1, " \n");
    do_char_log(cn, 1, "Total : %d items.\n", count);
}

void do_look_player_inventory(int cn, char *cv)
{
    int n, in;
    int count = 0;

    int co = dbatoi(cv);
    if (!IS_SANECHAR(co)) {
        do_char_log(cn, 0, "Bad character: %s!\n", cv);
        return;
    }
    do_char_log(cn, 1, "Inventory contents for : %s\n", world.chars[co].name);
    do_char_log(cn, 1, "-----------------------------------\n");

    for (n = 0; n < 40; n++) {
        if ((in = world.chars[co].item[n]) != 0) {
            do_char_log(cn, 1, "%6d: %s\n", in, world.items[in].name);
            count++;
        }
    }

    do_char_log(cn, 1, " \n");
    do_char_log(cn, 1, "Total : %d items.\n", count);
}

void do_look_player_equipment(int cn, char *cv)
{
    int n, in;
    int count = 0;

    int co = dbatoi(cv);
    if (!IS_SANECHAR(co)) {
        do_char_log(cn, 0, "Bad character: %s!\n", cv);
        return;
    }
    do_char_log(cn, 1, "Equipment for : %s\n", world.chars[co].name);
    do_char_log(cn, 1, "-----------------------------------\n");

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[co].worn[n]) != 0) {
            do_char_log(cn, 1, "%6d: %s\n", in, world.items[in].name);
            count++;
        }
    }

    do_char_log(cn, 1, " \n");
    do_char_log(cn, 1, "Total : %d items.\n", count);
}

void do_steal_player(int cn, char *cv, char *ci)
{
    int n;
    int i_index = 0;
    char found_i = 0;
    char found_d = 0;
    char found_e = 0;

    int co = dbatoi(cv);
    int in = atoi(ci);

    if (!IS_SANECHAR(co)) {
        do_char_log(cn, 0, "Bad character: %s!\n", cv);
        return;
    } else if (in == 0) {
        return;
    }

    //look through depot and inventory for this item
    for (n = 0; n < 40; n++) {
        if ((unsigned int)in == world.chars[co].item[n]) {
            i_index = n;
            found_i = !(0);
            break;
        }
    }

    if (!found_i) {
        for (n = 0; n < 62; n++) {
            if ((unsigned int)in == world.chars[co].depot[n]) {
                i_index = n;
                found_d = !(0);
                break;
            }
        }
    }

    if (!found_i && !found_d) {
        for (n = 0; n < 20; n++) {
            if ((unsigned int)in == world.chars[co].worn[n]) {
                i_index = n;
                found_e = !(0);
                break;
            }
        }
    }

    if (found_i | found_d | found_e) {
        if (god_give_char(in, cn)) {
            if (found_i) {
                world.chars[co].item[i_index] = 0;
            } else if (found_d) {
                world.chars[co].depot[i_index] = 0;
            } else if (found_e) {
                world.chars[co].worn[i_index] = 0;
            }

            do_char_log(cn, 1, "You stole %s from %s.", world.items[in].reference, world.chars[co].name);
        } else {
            do_char_log(cn, 0, "You cannot take the %s because your inventory is full.\n", world.items[in].reference);
        }
    } else {
        do_char_log(cn, 0, "Item not found.\n");
    }
}

static inline void map_add_light(int x, int y, int v)
{
    unsigned int m;
    // if (x<0 || x>=MAPX || y<0 || y>=MAPY || v==0) return;

    m = x + y * MAPX;

    world.map[m].light += v;

    if (world.map[m].light < 0) {
        //              xlog("Error in light computations at %d,%d (+%d=%d).",x,y,v,world.map[m].light);
        world.map[m].light = 0;
    }
}

void do_add_light(int xc, int yc, int stren)
{
    int x, y, xs, ys, xe, ye, v, d, flag;
    unsigned long long prof;

    prof = game().profiler.start();

    map_add_light(xc, yc, stren);

    if (stren < 0) {
        flag = 1;
        stren = -stren;
    } else {
        flag = 0;
    }

    xs = max(0, xc - LIGHTDIST);
    ys = max(0, yc - LIGHTDIST);
    xe = min(MAPX - 1, xc + 1 + LIGHTDIST);
    ye = min(MAPY - 1, yc + 1 + LIGHTDIST);

    for (y = ys; y < ye; y++) {
        for (x = xs; x < xe; x++) {
            if (x == xc && y == yc) {
                continue;
            }
            if ((xc - x) * (xc - x) + (yc - y) * (yc - y) > (LIGHTDIST * LIGHTDIST + 1)) {
                continue;
            }
            if ((v = game().visibility.can_see_from(xc, yc, x, y, LIGHTDIST)) != 0) {
                d = stren / (v * (abs(xc - x) + abs(yc - y)));
                if (flag) {
                    map_add_light(x, y, -d);
                } else {
                    map_add_light(x, y, d);
                }
            }
        }
    }
    game().profiler.stop(9, prof);
}

// will put citem into item[X], X being the first free slot.
// returns the slot number on success, -1 otherwise.
int do_store_item(int cn)
{
    int n;

    if (world.chars[cn].citem & 0x80000000) {
        return -1;
    }

    for (n = 0; n < 40; n++) {
        if (!world.chars[cn].item[n]) {
            break;
        }
    }

    if (n == 40) {
        return -1;
    }

    world.chars[cn].item[n] = world.chars[cn].citem;
    world.chars[cn].citem = 0;

    do_update_char(cn);

    return n;
}

int do_swap_item(int cn, int n)
{
    int tmp, in, m;
    static const char *at_text[5] = {"not brave enough", "not determined enough", "not intuitive enough",
                                     "not agile enough", "not strong enough"};

    if (world.chars[cn].citem & 0x80000000) {
        return -1;
    }

    if (n < 0 || n > 19) {
        return -1; // sanity check
    }
    tmp = world.chars[cn].citem;

    // check prerequisites:
    if (tmp) {
        if (world.items[tmp].driver == IDR_PERSONAL && world.items[tmp].data[IDD_PERSONAL_OWNER] != (unsigned int)cn) {
            if (world.items[tmp].data[IDD_PERSONAL_OWNER] == 0) {
                char buf[300];

                world.items[tmp].data[IDD_PERSONAL_OWNER] = cn;

                sprintf(buf, "%s Engraved in it are the letters \"%s\".", world.items[tmp].description,
                        world.chars[cn].name);
                if (strlen(buf) < 200) {
                    strcpy(world.items[tmp].description, buf);
                }
            } else {
                do_char_log(cn, 0, "The gods frown at your attempt to wear another ones %s.\n",
                            world.items[tmp].reference);
                return -1;
            }
        }
        for (m = 0; m < 5; m++) {
            if (world.items[tmp].attrib[m][2] > world.chars[cn].attrib[m][0]) {
                do_char_log(cn, 0, "You're %s to use that.\n", at_text[m]);
                return -1;
            }
        }
        for (m = 0; m < 50; m++) {
            if (world.items[tmp].skill[m][2] > world.chars[cn].skill[m][0]) {
                do_char_log(cn, 0, "You don't know how to use that.\n");
                return -1;
            }
            if (world.items[tmp].skill[m][2] && !world.chars[cn].skill[m][0]) {
                do_char_log(cn, 0, "You don't know how to use that.\n");
                return -1;
            }
        }
        if (world.items[tmp].hp[2] > world.chars[cn].hp[0]) {
            do_char_log(cn, 0, "You don't have enough life force to use that.\n");
            return -1;
        }
        if (world.items[tmp].end[2] > world.chars[cn].end[0]) {
            do_char_log(cn, 0, "You don't have enough endurance to use that.\n");
            return -1;
        }
        if (world.items[tmp].mana[2] > world.chars[cn].mana[0]) {
            do_char_log(cn, 0, "You don't have enough mana to use that.\n");
            return -1;
        }

        if ((world.items[tmp].driver == IDR_SKUAWEAPON && (world.chars[cn].kindred & KIN_PURPLE)) ||
            (world.items[tmp].driver == IDR_PURPLEWEAPON && !(world.chars[cn].kindred & KIN_PURPLE)) ||
            (world.items[tmp].driver == IDR_SEYANSWORD && !(world.chars[cn].kindred & KIN_SEYAN_DU))) {
            do_char_log(cn, 0, "Ouch. That hurt.\n");
            return -1;
        }

        if (world.items[tmp].min_rank > points2rank(world.chars[cn].points_tot)) {
            do_char_log(cn, 0, "You're not experienced enough to use that.\n");
            return -1;
        }

        // check for correct placement:
        switch (n) {
        case WN_HEAD:
            if (!(world.items[tmp].placement & PL_HEAD)) {
                return -1;
            } else {
                break;
            }
        case WN_NECK:
            if (!(world.items[tmp].placement & PL_NECK)) {
                return -1;
            } else {
                break;
            }
        case WN_BODY:
            if (!(world.items[tmp].placement & PL_BODY)) {
                return -1;
            } else {
                break;
            }
        case WN_ARMS:
            if (!(world.items[tmp].placement & PL_ARMS)) {
                return -1;
            } else {
                break;
            }
        case WN_BELT:
            if (!(world.items[tmp].placement & PL_BELT)) {
                return -1;
            } else {
                break;
            }
        case WN_LEGS:
            if (!(world.items[tmp].placement & PL_LEGS)) {
                return -1;
            } else {
                break;
            }
        case WN_FEET:
            if (!(world.items[tmp].placement & PL_FEET)) {
                return -1;
            } else {
                break;
            }
        case WN_LHAND:
            if (!(world.items[tmp].placement & PL_SHIELD)) {
                return -1;
            }
            if ((in = world.chars[cn].worn[WN_RHAND]) != 0 && (world.items[in].placement & PL_TWOHAND)) {
                return -1;
            }
            break;
        case WN_RHAND:
            if (!(world.items[tmp].placement & PL_WEAPON)) {
                return -1;
            }
            if ((world.items[tmp].placement & PL_TWOHAND) && world.chars[cn].worn[WN_LHAND]) {
                return -1;
            }
            break;
        case WN_CLOAK:
            if (!(world.items[tmp].placement & PL_CLOAK)) {
                return -1;
            } else {
                break;
            }
        case WN_RRING:
        case WN_LRING:
            if (!(world.items[tmp].placement & PL_RING)) {
                return -1;
            } else {
                break;
            }
        default:
            return -1;
        }
    }

    world.chars[cn].citem = world.chars[cn].worn[n];
    world.chars[cn].worn[n] = tmp;

    do_update_char(cn);

    return n;
}

/* replaced by may_attack_message()
   int do_mayattack(int cn,int co)
   {
        int m1,m2,f;

        if (!(world.chars[cn].flags&CF_PLAYER)) return 1;
        if (!(world.chars[co].flags&CF_PLAYER)) return 1;

        m1=world.chars[cn].x+world.chars[cn].y*MAPX;
        m2=world.chars[co].x+world.chars[co].y*MAPX;
        f=world.map[m1].flags&world.map[m2].flags;  // make sure we take only flags present on both player's location

        if (f&MF_ARENA) return 1;

        if ((world.chars[cn].kindred&KIN_PURPLE) && (world.chars[co].kindred&KIN_PURPLE)) return 1;

        return 0;
   }
 */

/* Check if cn may attack co. if (msg), tell cn if not. */
int may_attack_msg(int cn, int co, int msg)
{
    int m1, m2;

    if (!IS_SANECHAR(cn) || !IS_SANECHAR(co)) {
        return 1;
    }

    // unsafe gods may attack anyone
    if (world.chars[cn].flags & CF_GOD && !(world.chars[cn].flags & CF_SAFE)) {
        return 1;
    }

    // unsafe gods may be attacked by anyone!
    if (world.chars[co].flags & CF_GOD && !(world.chars[co].flags & CF_SAFE)) {
        return 1;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (IS_COMPANION(cn) && world.chars[cn].data[NPD_DIEAT] == 0) {
        cn = world.chars[cn].data[CHD_MASTER];
        if (!IS_SANECHAR(cn)) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // NPCs may attack anyone, anywhere
    if (!IS_PLAYER(cn)) {
        return 1;
    }

    // Check for NOFIGHT
    m1 = XY2M(world.chars[cn].x, world.chars[cn].y);
    m2 = XY2M(world.chars[co].x, world.chars[co].y);
    if ((world.map[m1].flags | world.map[m2].flags) & MF_NOFIGHT) {
        if (msg) {
            do_char_log(cn, 0, "You can't attack anyone here!\n");
        }
        return 0;
    }

    // player GC? act as if he would try to attack the master of the GC instead
    if (IS_COMPANION(co) && world.chars[co].data[NPD_DIEAT] == 0) {
        co = world.chars[co].data[CHD_MASTER];
        if (!IS_SANECHAR(co)) {
            return 1; // um, lets him try to kill this GC - it's got bad values anway
        }
    }

    // Check for plr-npc (OK)
    if (!IS_PLAYER(cn) || !IS_PLAYER(co)) {
        return 1;
    }

    // Both are players. Check for Arena (OK)
    if (world.map[m1].flags & world.map[m2].flags & MF_ARENA) {
        return 1;
    }

    // Check if aggressor is purple
    if (!IS_PURPLE(cn)) {
        if (msg) {
            do_char_log(cn, 0, "You can't attack other players! You're not a follower of the Purple One.\n");
        }
        return 0;
    }

    // Check if victim is purple
    if (!IS_PURPLE(co)) {
        if (msg) {
            do_char_log(cn, 0, "You can't attack %s! %s's not a follower of the Purple One.\n", world.chars[co].name,
                        IS_FEMALE(co) ? "She" : "He");
        }
        return 0;
    }

    // See if the ranks match:
    /*if (points2rank(world.chars[cn].points_tot)<9 && points2rank(world.chars[co].points_tot)>=9) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. %s is an officer, but you are not.\n",
	                world.chars[co].name,
	                (world.chars[co].kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (points2rank(world.chars[cn].points_tot)>=9 && points2rank(world.chars[co].points_tot)<9) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. You are an officer, but %s is not.\n",
	                world.chars[co].name,
	                (world.chars[co].kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (points2rank(world.chars[cn].points_tot)<20 && points2rank(world.chars[co].points_tot)>=20) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. %s is of noble birth, but you are not.\n",
	                world.chars[co].name,
	                (world.chars[co].kindred&KIN_MALE) ? "He" : "She");
	        return 0;
	   }
	   if (points2rank(world.chars[cn].points_tot)>=20 && points2rank(world.chars[co].points_tot)<20) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. You are of noble birth, but %s is not.\n",
	                world.chars[co].name,
	                (world.chars[co].kindred&KIN_MALE) ? "he" : "she");
	        return 0;
	   }
	   if (points2rank(world.chars[cn].points_tot)<9 && abs(points2rank(world.chars[cn].points_tot)-points2rank(world.chars[co].points_tot))>3) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. The rank difference is too large.\n",world.chars[co].name);
	        return 0;
	   }
	   if (points2rank(world.chars[cn].points_tot)<20 && abs(points2rank(world.chars[cn].points_tot)-points2rank(world.chars[co].points_tot))>5) {
	        if (msg) do_char_log(cn,0,"You're not allowed to attack %s. The rank difference is too large.\n",world.chars[co].name);
	        return 0;
	   }*/

    if (abs(points2rank(world.chars[cn].points_tot) - points2rank(world.chars[co].points_tot)) > 3) {
        if (msg) {
            do_char_log(cn, 0, "You're not allowed to attack %s. The rank difference is too large.\n",
                        world.chars[co].name);
        }
        return 0;
    }

    return 1;
}

void do_check_new_level(int cn)
{
    int hp = 0, end = 0, mana = 0, diff, rank, temp, n;

    if (!IS_PLAYER(cn)) {
        return;
    }

    rank = points2rank(world.chars[cn].points_tot);

    if (world.chars[cn].data[CHD_RANKBONUS] < rank) {
        if (world.chars[cn].kindred & (KIN_TEMPLAR | KIN_ARCHTEMPLAR)) {
            hp = 15;
            end = 10;
            mana = 5;
        }
        if (world.chars[cn].kindred & (KIN_MERCENARY | KIN_SORCERER | KIN_WARRIOR | KIN_SEYAN_DU)) {
            hp = 10;
            end = 10;
            mana = 10;
        }
        if (world.chars[cn].kindred & (KIN_HARAKIM | KIN_ARCHHARAKIM)) {
            hp = 5;
            end = 10;
            mana = 15;
        }
        if (hp == 0) {
            return;
        }

        diff = rank - world.chars[cn].data[CHD_RANKBONUS];
        world.chars[cn].data[CHD_RANKBONUS] = rank;

        if (diff == 1) {
            do_char_log(cn, 0,
                        "You rose a level! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                        hp * diff, end * diff, mana * diff);
        } else {
            do_char_log(cn, 0,
                        "You rose %d levels! Congratulations! You received %d hitpoints, %d endurance and %d mana.\n",
                        diff, hp * diff, end * diff, mana * diff);
        }
        /* CS, 991203: Announce the player's new rank */
        temp = (world.chars[cn].kindred & KIN_PURPLE) ? CT_PRIEST : CT_LGUARD;
        // Find a character with appropriate template
        for (n = 1; n < MAXCHARS; n++) {
            if (world.chars[n].used != USE_ACTIVE) {
                continue;
            }
            if (world.chars[n].flags & CF_BODY) {
                continue;
            }
            if (world.chars[n].temp == temp) {
                break;
            }
        }
        // Have him yell it out
        if (n < MAXCHARS) {
            char message[100];
            sprintf(message, "Hear ye, hear ye! %s has attained the rank of %s!", world.chars[cn].name,
                    rank_name[rank]);
            do_shout(n, message);
        }

        world.chars[cn].hp[1] = hp * rank;
        world.chars[cn].end[1] = end * rank;
        world.chars[cn].mana[1] = mana * rank;

        do_update_char(cn);
    }
}

/* CS, 991103: Tell when a certain player last logged on. */
void do_seen(int cn, char *cco)
{
    int co;
    time_t last_date, current_date;
    int days;
    const char *when;
    char interval[50];

    if (!*cco) {
        do_char_log(cn, 0, "When was WHO last seen?\n");
        return;
    }

    // numeric only for deities
    if (isdigit(*cco) && ((world.chars[cn].flags & (CF_IMP | CF_GOD | CF_USURP)) == 0)) {
        co = 0;
    } else {
        co = dbatoi_self(cn, cco);
    }

    if (!co) {
        do_char_log(cn, 0, "I've never heard of %s.\n", cco);
        return;
    }

    if (!IS_PLAYER(co)) {
        do_char_log(cn, 0, "%s is not a player.\n", world.chars[co].name);
        return;
    }

    if (!(world.chars[cn].flags & CF_GOD) && (world.chars[co].flags & CF_GOD)) {
        do_char_log(cn, 0, "No one knows when the gods where last seen.\n");
        return;
    }

    if (world.chars[cn].flags & (CF_IMP | CF_GOD)) {
        time_t last, now;
        struct tm tlast, tnow, *tmp;

        last = max(world.chars[co].login_date, world.chars[co].logout_date);
        now = merc_time();

        tmp = localtime(&last);
        tlast = *tmp;
        tmp = localtime(&now);
        tnow = *tmp;

        do_char_log(cn, 2,
                    "%s was last seen on %04d-%02d-%02d %02d:%02d:%02d (time now: %04d-%02d-%02d %02d:%02d:%02d)\n",
                    world.chars[co].name, tlast.tm_year + 1900, tlast.tm_mon + 1, tlast.tm_mday, tlast.tm_hour,
                    tlast.tm_min, tlast.tm_sec, tnow.tm_year + 1900, tnow.tm_mon + 1, tnow.tm_mday, tnow.tm_hour,
                    tnow.tm_min, tnow.tm_sec);

        if (world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & CF_INVISIBLE)) {
            do_char_log(cn, 2, "PS: %s is online right now!\n", world.chars[co].name);
        }

    } else {
        last_date = max(world.chars[co].login_date, world.chars[co].logout_date) / (24 * 3600);
        current_date = merc_time() / (24 * 3600);
        days = current_date - last_date;
        switch (days) {
        case 0:
            when = "earlier today";
            break;
        case 1:
            when = "yesterday";
            break;
        case 2:
            when = "the day before yesterday";
            break;
        default:
            sprintf(interval, "%d days ago", days);
            when = interval;
            break;
        }
        do_char_log(cn, 1, "%s was last seen %s.\n", world.chars[co].name, when);
    }
}

/* CS, 991204: Do not fight back if spelled */
void do_spellignore(int cn)
{
    world.chars[cn].flags ^= CF_SPELLIGNORE;
    if (world.chars[cn].flags & CF_SPELLIGNORE) {
        do_char_log(cn, 1, "Now ignoring spell attacks.\n");
    } else {
        do_char_log(cn, 1, "Now reacting to spell attacks.\n");
    }
}

/* CS, 000209: Remember PvP attacks */
void remember_pvp(int cn, int co)
{
    int mf;
    mf = world.map[XY2M(world.chars[cn].x, world.chars[cn].y)].flags;
    if (mf & MF_ARENA) {
        return; // Arena attacks don't count
    }
    /* Substitute masters for companions, some sanity checks */
    if (!IS_SANEUSEDCHAR(cn)) {
        return;
    }
    if (IS_COMPANION(cn)) {
        cn = world.chars[cn].data[CHD_MASTER];
    }
    if (!IS_SANEPLAYER(cn)) {
        return;
    }
    if (!IS_PURPLE(cn)) {
        return;
    }

    if (!IS_SANEUSEDCHAR(co)) {
        return;
    }
    if (IS_COMPANION(co)) {
        co = world.chars[co].data[CHD_MASTER];
    }
    if (!IS_SANEPLAYER(co)) {
        return;
    }

    if (cn == co) {
        return;
    }

    world.chars[cn].data[CHD_ATTACKTIME] = world.globals->ticker;
    world.chars[cn].data[CHD_ATTACKVICT] = co;
}
