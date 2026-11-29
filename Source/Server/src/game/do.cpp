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
#include "game/depot.h"
#include "app/app.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/god/god.h"
#include "game/do.h"

/* whether other ignores us: its ignore list (data 30-38, unless flag is
   set) or its ignore-everything list (50-58) */
int Character::ignored_by(Character other, int flag) const
{
    int cn = nr(), co = other.nr();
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

void do_shout(int cn, char *text)
{
    char buf[256];
    int n;

    if (!text) {
        Character(cn).log(0, "Shout. Yes. Shout it will be. But what do you want to shout?\n");
        return;
    }

    if (world.chars[cn].a_end < 50000) {
        Character(cn).log(0, "You're too exhausted to shout!\n");
        return;
    }

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to shout, but you only produce a croaking sound.\n");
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
            ((!(world.chars[n].flags & CF_NOSHOUT) && !Character(cn).ignored_by(Character(n), 0)) ||
             (world.chars[cn].flags & CF_GOD))) {
            Character(n).log(3, "%s", buf);
        }
    }

    if (world.chars[cn].flags & (CF_PLAYER)) {
        chlog(cn, "Shouts \"%s\"", text);
    }
}

/* Group tell */
void do_afk(int cn, char *msg)
{
    if (world.chars[cn].data[CHD_AFK]) {
        Character(cn).log(1, "Back.\n");
        world.chars[cn].data[CHD_AFK] = 0;
    } else {
        world.chars[cn].data[CHD_AFK] = 1;
        if (msg != NULL) {
            Character(cn).log(1, "Away. Use #afk again to show you're back. Message:\n");
            sprintf(world.chars[cn].text[0], "%-.48s", msg);
            Character(cn).log(3, "  \"%s\"\n", world.chars[cn].text[0]);
        } else {
            Character(cn).log(1, "Away. Use #afk again to show you're back.\n");
            world.chars[cn].text[0][0] = '\0';
        }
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

/*	added by SoulHunter 01.05.2000	*/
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
        return Character(cn).find_named(text).nr();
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
        return Character::find(text).nr();
    }
}

/* The creator password: a player who says it becomes a greater god.
   god_password_hash in server.conf holds its crypt() hash (yescrypt,
   SHA-512, ... or the original DES "k7..." form: crypt() takes the method
   and salt from the hash). Empty or unset: nobody can. */
static int is_god_password(const char *text)
{
    const char *hash = app().config.get("god_password_hash", "");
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
            Character(cn).log(0, "Oops, you're a bit too fast for me!\n");
            return;
        }
    }

    if (is_god_password(text)) {
        world.chars[cn].flags |= CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;
        Character(cn).log(0, "Yes, Sire, I recognise you!\n");
        game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 0,
                            "openMerc RECOGNISES ITS CREATOR!\n");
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
        Character(cn).log(0, "Use #help instead.\n");
    }

    // direct log write from client
    if (*text == '|') {
        chlog(cn, "%s", text);
        return;
    }

    if (*text == '#' || *text == '/') {
        Character(cn).command(text + 1);
        return;
    }

    ptr = text;

    if (world.chars[cn].flags & CF_SHUTUP) {
        Character(cn).log(0, "You try to say something, but you only produce a croaking sound.\n");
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
        game().map.area_say(Character(cn), world.chars[cn].x, world.chars[cn].y, ptr);
    } else {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, ptr);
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
            game().map.area_sound(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, s);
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
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 3, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, buf);
    } else {
        game().map.area_log(Character(), Character(), world.chars[cn].x, world.chars[cn].y, 1, "%.30s: \"%.300s\"\n",
                            world.chars[cn].name, buf);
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
        Character(cn).log(0, "When was WHO last seen?\n");
        return;
    }

    // numeric only for deities
    if (isdigit(*cco) && ((world.chars[cn].flags & (CF_IMP | CF_GOD | CF_USURP)) == 0)) {
        co = 0;
    } else {
        co = dbatoi_self(cn, cco);
    }

    if (!co) {
        Character(cn).log(0, "I've never heard of %s.\n", cco);
        return;
    }

    if (!Character(co).is_player()) {
        Character(cn).log(0, "%s is not a player.\n", world.chars[co].name);
        return;
    }

    if (!(world.chars[cn].flags & CF_GOD) && (world.chars[co].flags & CF_GOD)) {
        Character(cn).log(0, "No one knows when the gods where last seen.\n");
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

        Character(cn).log(
                2, "%s was last seen on %04d-%02d-%02d %02d:%02d:%02d (time now: %04d-%02d-%02d %02d:%02d:%02d)\n",
                world.chars[co].name, tlast.tm_year + 1900, tlast.tm_mon + 1, tlast.tm_mday, tlast.tm_hour,
                tlast.tm_min, tlast.tm_sec, tnow.tm_year + 1900, tnow.tm_mon + 1, tnow.tm_mday, tnow.tm_hour,
                tnow.tm_min, tnow.tm_sec);

        if (world.chars[co].used == USE_ACTIVE && !(world.chars[co].flags & CF_INVISIBLE)) {
            Character(cn).log(2, "PS: %s is online right now!\n", world.chars[co].name);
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
        Character(cn).log(1, "%s was last seen %s.\n", world.chars[co].name, when);
    }
}

/* CS, 991204: Do not fight back if spelled */
void do_spellignore(int cn)
{
    world.chars[cn].flags ^= CF_SPELLIGNORE;
    if (world.chars[cn].flags & CF_SPELLIGNORE) {
        Character(cn).log(1, "Now ignoring spell attacks.\n");
    } else {
        Character(cn).log(1, "Now reacting to spell attacks.\n");
    }
}
