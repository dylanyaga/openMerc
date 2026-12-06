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
#include "game/character_kind.h"
#include "game/depot.h"
#include "app/app.h"
#include "app/game.h"
#include "app/game_log.h"
#include "core/helper.h"
#include "game/do.h"

/* whether other ignores us: its ignore list (unless flag is set) or its
   ignore-everything list; all ten names of each (the loops stopped one
   short, so the tenth name added was listed but not ignored) */
int Character::ignored_by(Character other, int flag) const
{
    int cn = nr();
    int n;

    if (!flag) {
        for (n = CHD_IGNORE1ST; n <= CHD_IGNORELAST; n++) {
            if (other->data[n] == cn) {
                return 1;
            }
        }
    }

    for (n = CHD_HARDIGNORE1ST; n <= CHD_HARDIGNORELAST; n++) {
        if (other->data[n] == cn) {
            return 1;
        }
    }

    return 0;
}

void Character::shout(char *text) const
{
    Character cn = *this;
    char buf[256];

    if (!text) {
        cn.log(0, "Shout. Yes. Shout it will be. But what do you want to shout?\n");
        return;
    }

    if (cn->a_end < 50000) {
        cn.log(0, "You're too exhausted to shout!\n");
        return;
    }

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to shout, but you only produce a croaking sound.\n");
        return;
    }

    cn->a_end -= 50000;

    if (cn.is_invisible()) {
        sprintf(buf, "Somebody shouts: \"%.200s\"\n", text);
    } else {
        sprintf(buf, "%.30s shouts: \"%.200s\"\n", cn->name, text);
    }

    for (Character co : Character::all()) {
        if ((co.has(CF_PLAYER | CF_USURP) || co->temp == CT_LGUARD) && co->used == USE_ACTIVE &&
            ((!co.has(CF_NOSHOUT) && !cn.ignored_by(co, 0)) || cn.is_god())) {
            co.log(3, "%s", buf);
        }
    }

    if (cn.is_player()) {
        chlog(cn.nr(), "Shouts \"%s\"", text);
    }
}

/* Group tell */
void Character::toggle_afk(char *msg) const
{
    Character cn = *this;
    if (cn->data[CHD_AFK]) {
        cn.log(1, "Back.\n");
        cn->data[CHD_AFK] = 0;
    } else {
        cn->data[CHD_AFK] = 1;
        if (msg != NULL) {
            cn.log(1, "Away. Use #afk again to show you're back. Message:\n");
            format_text(cn->text[0], "%-.48s", msg);
            cn.log(3, "  \"%s\"\n", cn->text[0]);
        } else {
            cn.log(1, "Away. Use #afk again to show you're back.\n");
            cn->text[0][0] = '\0';
        }
    }
}

bool Character::has_in_group(Character co) const
{
    Character cn = *this;
    int n;

    for (n = 1; n < 10; n++) {
        if (cn->data[n] == co.nr()) {
            return true;
        }
    }

    return false;
}

/*	added by SoulHunter 01.05.2000	*/
/* --SH end */

/* digits as a character number: 0 (nobody, as for an unknown name) outside
   1..MAXCHARS-1 (a bigger number named a record past the array) */
static int char_number(const char *text)
{
    long nr = strtol(text, NULL, 10);
    return nr >= 1 && nr < MAXCHARS ? (int)nr : 0;
}

int Character::char_from_arg(const char *text) const
{
    Character cn = *this;
    if (!text) {
        return cn.nr();
    }
    if (!*text) {
        return cn.nr(); // no text means self - easier to do here
    }
    if (isdigit(*text)) {
        return char_number(text);
    } else {
        return cn.find_named(text).nr();
    }
}

int dbatoi(const char *text)
{
    if (!text) {
        return 0;
    }
    if (isdigit(*text)) {
        return char_number(text);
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

// checks for "bad" words in player talking and mutes them
void Player::player_analyser(char *text) const
{
    Character cn = *this;
    if (cn.has(CF_SHUTUP)) {
        return;
    }

    if (game().names.is_bad_word(text)) {
        cn->data[CHD_BADWORDS] += seconds(50);
        if (cn->data[CHD_BADWORDS] > minutes(2)) {
            cn.log(0, "Don't say I didn't warn you. Now I'll shut your mouth for you!\n");
            cn->flags |= CF_SHUTUP;
            chlog(cn.nr(), "Auto-Shutup for \"%s\" (%d)", text, cn->data[CHD_BADWORDS] / TICKS);
        } else if (cn->data[CHD_BADWORDS] > seconds(80)) {
            cn.log(0, "My, what a filthy mouth you have. You'd better keep it closed for a while!\n");
            chlog(cn.nr(), "Bad-Mouth warning for \"%s\" (%d)", text, cn->data[CHD_BADWORDS] / TICKS);
        }
    }
}

void CharacterKind::say(Character cn, char *text) const
{
    const char *ptr;
    int n, m, in;

    check_words(cn, text);

    if (*text != '|' && talks_too_fast(cn)) {
        return;
    }

    if (is_god_password(text)) {
        cn->flags |= CF_GREATERGOD | CF_GOD | CF_IMMORTAL | CF_CREATOR | CF_STAFF | CF_IMP;
        cn.log(0, "Yes, Sire, I recognise you!\n");
        game().map.area_log(Character(cn), Character(), cn->x, cn->y, 0, "openMerc RECOGNISES ITS CREATOR!\n");
        return;
    }

    if ((strcmp(text, "Skua!") == 0 && !(cn->kindred & KIN_PURPLE)) ||
        (strcmp(text, "Purple!") == 0 && (cn->kindred & KIN_PURPLE))) {
        if (cn->luck > 100) {
            if (cn->a_hp < cn->hp[ST_TOTAL] * 200) {
                cn->a_hp += 50000 + RANDOM(100000);
                if (cn->a_hp > to_milli(cn->hp[ST_TOTAL])) {
                    cn->a_hp = to_milli(cn->hp[ST_TOTAL]);
                }
                cn->luck -= 25;
            }
            if (cn->a_end < cn->end[ST_TOTAL] * 200) {
                cn->a_end += 50000 + RANDOM(100000);
                if (cn->a_end > to_milli(cn->end[ST_TOTAL])) {
                    cn->a_end = to_milli(cn->end[ST_TOTAL]);
                }
                cn->luck -= 10;
            }
            if (cn->a_mana < cn->mana[ST_TOTAL] * 200) {
                cn->a_mana += 50000 + RANDOM(100000);
                if (cn->a_mana > to_milli(cn->mana[ST_TOTAL])) {
                    cn->a_mana = to_milli(cn->mana[ST_TOTAL]);
                }
                cn->luck -= 50;
            }
        }
    }

    if (strcmp(text, "help") == 0) {
        cn.log(0, "Use #help instead.\n");
    }

    // direct log write from client
    if (*text == '|') {
        chlog(cn.nr(), "%s", text);
        return;
    }

    if (*text == '#' || *text == '/') {
        cn.command(text + 1);
        return;
    }

    ptr = text;

    if (cn.has(CF_SHUTUP)) {
        cn.log(0, "You try to say something, but you only produce a croaking sound.\n");
        return;
    }

    m = XY2M(cn->x, cn->y);
    if (Tile(m).has(MF_UWATER)) {
        for (n = 0; n < MAXSPELL; n++) {
            if ((in = cn->spell[n]) != 0 && Item(in)->temp == IT_GREENPILL) {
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

    say_aloud(cn, ptr);

    if (m == 4) {
        if (cn.active() && !cn.is_god()) { /* what #slap's checks let through */
            cn.slap(Character());
        }
        chlog(cn.nr(), "Punished for trying to fake another character");
    }
    if (logs_speech()) {
        chlog(cn.nr(), "Says \"%s\" %s", text, ptr != text ? ptr : "");
    }

    /* support for riddles (lab 9) */
    (void)game().riddles.hear(cn, text);
}

void CharacterKind::say_aloud(Character c, const char *line) const
{
    game().map.area_log(Character(), Character(), c->x, c->y, 1, "%.30s: \"%.300s\"\n", c->name, line);
}

/* CS, 991113: Enable selective seeing of an invisible players' name */
void PlayedKind::say_aloud(Character c, const char *line) const
{
    game().map.area_say(c, c->x, c->y, line);
}

void PlayerKind::check_words(Character c, char *text) const
{
    c.as_player().player_analyser(text);
}

bool PlayerKind::talks_too_fast(Character c) const
{
    c->data[CHD_SAYCOUNT] += CNTSAY;
    if (c->data[CHD_SAYCOUNT] > MAXSAY) {
        c.log(0, "Oops, you're a bit too fast for me!\n");
        return true;
    }
    return false;
}

static void process_options(Character cn, char *buf)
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
            game().map.area_sound(Character(cn), Character(), cn->x, cn->y, s);
        }
    }
}

void Character::speak(const char *format, ...) const
{
    Character cn = *this;
    va_list args;
    char buf[1024];

    va_start(args, format);
    vsprintf(buf, format, args);
    va_end(args);

    process_options(cn, buf);

    if (cn.is_player()) {
        game().map.area_log(Character(), Character(), cn->x, cn->y, 3, "%.30s: \"%.300s\"\n", cn->name, buf);
    } else {
        game().map.area_log(Character(), Character(), cn->x, cn->y, 1, "%.30s: \"%.300s\"\n", cn->name, buf);
    }
}

/* CS, 991103: Tell when a certain player last logged on. */
void Character::tell_last_seen(char *cco) const
{
    Character cn = *this;
    Character co;
    time_t last_date, current_date;
    int days;
    const char *when;
    char interval[50];

    if (!*cco) {
        cn.log(0, "When was WHO last seen?\n");
        return;
    }

    // numeric only for deities
    if (isdigit(*cco) && (cn.has(CF_IMP | CF_GOD | CF_USURP) == 0)) {
        co = Character();
    } else {
        co = Character(cn.char_from_arg(cco));
    }

    if (!co) {
        cn.log(0, "I've never heard of %s.\n", cco);
        return;
    }

    if (!co.is_player()) {
        cn.log(0, "%s is not a player.\n", co->name);
        return;
    }

    if (!cn.is_god() && co.is_god()) {
        cn.log(0, "No one knows when the gods where last seen.\n");
        return;
    }

    if (cn.has(CF_IMP | CF_GOD)) {
        time_t last, now;
        struct tm tlast, tnow, *tmp;

        last = max(co->login_date, co->logout_date);
        now = merc_time();

        tmp = localtime(&last);
        tlast = *tmp;
        tmp = localtime(&now);
        tnow = *tmp;

        cn.log(2, "%s was last seen on %04d-%02d-%02d %02d:%02d:%02d (time now: %04d-%02d-%02d %02d:%02d:%02d)\n",
               co->name, tlast.tm_year + 1900, tlast.tm_mon + 1, tlast.tm_mday, tlast.tm_hour, tlast.tm_min,
               tlast.tm_sec, tnow.tm_year + 1900, tnow.tm_mon + 1, tnow.tm_mday, tnow.tm_hour, tnow.tm_min,
               tnow.tm_sec);

        if (co->used == USE_ACTIVE && !co.is_invisible()) {
            cn.log(2, "PS: %s is online right now!\n", co->name);
        }

    } else {
        last_date = max(co->login_date, co->logout_date) / (24 * 3600);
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
        cn.log(1, "%s was last seen %s.\n", co->name, when);
    }
}

/* CS, 991204: Do not fight back if spelled */
void Character::toggle_spellignore() const
{
    Character cn = *this;
    cn->flags ^= CF_SPELLIGNORE;
    if (cn.is_ignoring_spells()) {
        cn.log(1, "Now ignoring spell attacks.\n");
    } else {
        cn.log(1, "Now reacting to spell attacks.\n");
    }
}
