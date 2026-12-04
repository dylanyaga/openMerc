/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

/* Logging in and out (game/login_flow.h): moved from tick.cpp (and the
   queue, cap/set_cap, from helper.cpp) with the bodies unchanged. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "app/game.h"
#include "core/server.h"
#include "game/login_flow.h"
#include "storage/storage.h"
#include "app/game_log.h"
#include "game/god/god.h"

static const char intro_msg1[] = {
        "Welcome to openMerc, based on the Mercenaries of Astonia engine by Daniel Brockhaus, my friend!\n"};
static const char intro_msg2[] = {"May your visit here be... interesting.\n"};

static const char intro_msg3[] = {"\n"};
static const char intro_msg4[] = {"Use #help (or /help) to get a listing of the text commands.\n"};
//static char intro_msg4[]={"WARNING: Lag scrolls will only work if used not later than four minutes after lagging out!\n"};

static char secret[257] = {"\
Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943\
5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s\
8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56\
9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"};

unsigned int xcrypt(unsigned int val)
{
    unsigned int res = 0;

    res += (unsigned int)(secret[val & 255]);
    res += (unsigned int)(secret[(val >> 8) & 255]) << 8;
    res += (unsigned int)(secret[(val >> 16) & 255]) << 16;
    res += (unsigned int)(secret[(val >> 24) & 255]) << 24;

    res ^= 0x5a7ce52e;

    return res;
}

void LoginFlow::ask_new(Connection &c) const
{
    unsigned char buf[16] = {};
    int tmp;

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    c.challenge = tmp;
    c.state = LoginState::new_challenge;
    c.lasttick = globals()->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(c.nr(), buf, 16);

    game().motd.send(c.nr());
}

void LoginFlow::ask_existing(Connection &c) const
{
    unsigned char buf[16] = {};
    int tmp, cn;

    plog(c.nr(), "challenge_login");

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    c.challenge = tmp;
    c.state = LoginState::login_challenge;
    c.lasttick = globals()->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(c.nr(), buf, 16);

    cn = get_u32(c.inbuf + 1);
    if (cn < 1 || cn >= MAXCHARS) {
        plog(c.nr(), "sent wrong cn %d in challenge login", cn);
        log_out(Character(0), c.nr(), LO_CHALLENGE);
        return;
    }
    c.usnr = cn;
    c.pass1 = get_u32(c.inbuf + 5);
    c.pass2 = get_u32(c.inbuf + 9);

    game().motd.send(c.nr());
}

void LoginFlow::answer(Connection &c) const
{
    unsigned int tmp;

    tmp = get_u32(c.inbuf + 1);
    c.version = get_u32(c.inbuf + 5);
    c.race = get_u32(c.inbuf + 9);

    if (tmp != xcrypt(c.challenge)) {
        plog(c.nr(), "Challenge failed");
        log_out(Character(c.usnr), c.nr(), LO_CHALLENGE);
        return;
    }
    switch (c.state) {
    case LoginState::new_challenge:
        c.state = LoginState::newlogin;
        c.lasttick = globals()->ticker;
        break;
    case LoginState::login_challenge:
        c.state = LoginState::login;
        c.lasttick = globals()->ticker;
        break;
    case LoginState::challenge:
        c.state = LoginState::normal;
        c.lasttick = globals()->ticker;
        c.ltick = 0;
        break;
    default:
        plog(c.nr(), "Challenge reply at unexpected state");
    }

    plog(c.nr(), "Challenge ok");
}

void LoginFlow::check_idle(Connection &c) const
{
    if (globals()->ticker - c.lasttick > TICKS * 60) {
        plog(c.nr(), "Idle too long (protocol level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
    if (c.state == LoginState::exit) {
        return;
    }

    if (globals()->ticker - c.lasttick2 > TICKS * 60 * 15) {
        plog(c.nr(), "Idle too long (player level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
}

void Character::add_net(unsigned int net) const
{
    Character cn = *this;
    int n, m;

    for (n = 80; n < 89; n++) {
        if ((cn->data[n] & 0x00ffffff) == (net & 0x00ffffff)) {
            break;
        }
    }

    for (m = n; m > 80; m--) {
        cn->data[m] = cn->data[m - 1];
    }

    cn->data[CHD_NET1ST] = net;
}

void LoginFlow::create_character(Connection &c) const
{
    int cn, temp, tmp;
    unsigned char buf[16] = {};

    if (c.version < MINVERSION) {
        plog(c.nr(), "Client too old (%X). Logout demanded", c.version);
        log_out(Character(0), c.nr(), LO_VERSION);
        return;
    }
    if (game().bans.is_banned(c.addr)) {
        plog(c.nr(), "Banned, sent away");
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }
    if ((tmp = queue_place(Character(), c))) {
        plog(c.nr(), "Reached player cap, returned queue place %d, prio=%d", tmp, c.prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, c.prio);
        csend(c.nr(), buf, 16);

        c.state = LoginState::newcap;
        c.lasttick = globals()->ticker;
        c.lasttick2 = globals()->ticker;
        return;
    }
    temp = c.race;
    if (temp != CT_MERCENARY_M && temp != CT_TEMPLAR_M && temp != CT_HARAKIM_M && temp != CT_MERCENARY_F &&
        temp != CT_TEMPLAR_F && temp != CT_HARAKIM_F) {
        temp = 2;
    }

    cn = Character::create(temp, 1).nr();
    Character ch(cn);
    ch->player = c.nr();

    ch->temple_x = ch->tavern_x = HOME_MERCENARY_X;
    ch->temple_y = ch->tavern_y = HOME_MERCENARY_Y;

    ch->points = 0;
    ch->points_tot = 0;
    ch->luck = 205;

    globals()->players_created++;

    if (!ch.place_near(ch->temple_x, ch->temple_y, ch->temple_x, ch->temple_y)) {
        if (!ch.place_near(ch->temple_x + 3, ch->temple_y, ch->temple_x, ch->temple_y)) {
            if (!ch.place_near(ch->temple_x, ch->temple_y + 3, ch->temple_x, ch->temple_y)) {
                plog(c.nr(), "plr_newlogin(): could not drop new character");
                log_out(ch, c.nr(), LO_NOROOM);
                ch->used = 0;
                return;
            }
        }
    }

    ch->creation_date = merc_time();
    ch->login_date = merc_time();
    ch->flags |= CF_NEWUSER | CF_PLAYER;
    ch->addr = c.addr;
    ch.add_net(ch->addr);
    ch->mode = 1;
    ch.update();

    c.usnr = cn;
    c.pass1 = ch->pass1;
    c.pass2 = ch->pass2;

    buf[0] = SV_NEWPLAYER;
    put_u32(buf + 1, cn);
    put_u32(buf + 5, ch->pass1);
    put_u32(buf + 9, ch->pass2);
    put_u8(buf + 13, VERSION & 255);
    put_u8(buf + 14, (VERSION >> 8) & 255);
    put_u8(buf + 15, VERSION >> 16);
    csend(c.nr(), buf, 16);

    c.state = LoginState::normal;
    c.lasttick = globals()->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    plog(c.nr(), "Created new character");

    ch.log(1, "%s", intro_msg1);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg2);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg3);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg4);
    ch.log(1, " \n");

    if (c.passwd[0] && !(ch->flags & CF_PASSWD)) {
        god_change_pass(Character(cn), Character(cn), c.passwd);
    }

    // do_staff_log(2,"New player %s entered the game!\n",ch->name);
    game().announcer.announce(ch, Character(), "A new player has entered the game.\n");
    storage().player_login(cn);
}

void LoginFlow::log_in(Connection &c) const
{
    int cn, tmp, in, n;
    unsigned char buf[16] = {};

    if (c.version < MINVERSION) {
        plog(c.nr(), "Client too old (%X). Logout demanded", c.version);
        log_out(Character(0), c.nr(), LO_VERSION);
        return;
    }

    cn = c.usnr;

    if (cn <= 0 || cn >= MAXCHARS) {
        plog(c.nr(), "Login as %d denied (illegal cn)", cn);
        log_out(Character(0), c.nr(), LO_PARAMS);
        return;
    }
    Character ch(cn);

    // legacy quirk, kept on purpose: only pass1 is checked. The original
    // compared ch->pass2 with itself (always equal), so pass2 never counted.
    if (ch->pass1 != c.pass1) {
        plog(c.nr(), "Login as %s denied (pass1/pass2)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }
    if ((ch->flags & CF_PASSWD) && strcmp(ch->passwd, c.passwd)) {
        plog(c.nr(), "Login as %s denied (password)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (ch->used == USE_EMPTY) {
        plog(c.nr(), "Login as %s denied (deleted)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }
    if (!(ch->flags & CF_PLAYER)) { /* an NPC's number and pass1 took it over; told like a wrong password */
        plog(c.nr(), "Login as %s denied (not a player)", ch->name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (ch->used != USE_NONACTIVE && !(ch->flags & CF_CCP)) {
        plog(c.nr(), "Login as %s who is already active", ch->name);
        log_out(ch, ch->player, LO_IDLE);
    }

    if (ch->flags & CF_KICKED) {
        plog(c.nr(), "Login as %s denied (kicked)", ch->name);
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if (!(ch->flags & (CF_GOLDEN | CF_GOD)) && game().bans.is_banned(c.addr)) {
        chlog(cn, "Banned, sent away");
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if ((tmp = queue_place(ch, c))) {
        chlog(cn, "Reached player cap, returned queue place %d, prio=%d", tmp, c.prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, c.prio);
        csend(c.nr(), buf, 16);

        c.state = LoginState::cap;
        c.lasttick = globals()->ticker;
        c.lasttick2 = globals()->ticker;
        return;
    }

    ch->player = c.nr();

    if (!(ch->flags & CF_CCP) && (ch->flags & CF_GOD)) {
        ch->flags |= CF_INVISIBLE;
    }

    c.state = LoginState::normal;
    c.lasttick = globals()->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    buf[0] = SV_LOGIN_OK;
    put_u32(buf + 1, VERSION);
    csend(c.nr(), buf, 16);

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    ch->used = USE_ACTIVE;
    ch->login_date = merc_time();
    ch->addr = c.addr;
    ch.add_net(ch->addr);
    ch->current_online_time = 0;

    c.cpl.mode = -1; // "impossible" client default will force change

    if (!(ch->flags & CF_CCP)) {
        if (!ch.place_near(ch->tavern_x, ch->tavern_y, ch->tavern_x, ch->tavern_y)) {
            if (!ch.place_near(ch->tavern_x + 3, ch->tavern_y, ch->tavern_x, ch->tavern_y)) {
                if (!ch.place_near(ch->tavern_x, ch->tavern_y + 3, ch->tavern_x, ch->tavern_y)) {
                    plog(c.nr(), "plr_login(): could not drop new character");
                    log_out(ch, c.nr(), LO_NOROOM);
                    return;
                }
            }
        }
    }

    for (n = 0; n < MAXSPELL; n++) {
        if ((in = ch->spell[n])) {
            if (Item(in)->temp == SK_RECALL) {
                Item(in)->used = 0;
                ch->spell[n] = 0;
                chlog(cn, "CHEATER: removed active teleport");
            }
        }
    }

    ch.update();
    ch->tavern_x = ch->temple_x;
    ch->tavern_y = ch->temple_y;

    plog(c.nr(), "Login successful");

    ch.log(1, "%s", intro_msg1);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg2);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg3);
    ch.log(1, " \n");
    ch.log(1, "%s", intro_msg4);
    ch.log(1, " \n");

    if (c.passwd[0] && !(ch->flags & CF_PASSWD)) {
        god_change_pass(Character(cn), Character(cn), c.passwd);
    }

    if (!(ch->flags & CF_CCP) && (ch->flags & CF_GOD)) {
        ch.log(0, "Remember, you are invisible!\n");
    }

    game().announcer.announce(ch, Character(), "%s entered the game.\n", ch->name);
    storage().player_login(cn);
}

void LoginFlow::log_out(Character who, int nr, int reason) const
{
    int cn = who.nr();
    int n, in, co;
    unsigned char buf[16] = {};

    if (nr < 0 || nr >= MAXPLAYER) {
        nr = 0;
    }

    if (cn > 0 && cn < MAXCHARS && (who->player == nr || nr == 0) && (who->flags & CF_USURP)) {
        who->flags &= ~(CF_CCP | CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
        co = who->data[CHD_USURP];
        log_out(Character(co), 0, LO_SHUTDOWN);
    }

    if (cn > 0 && cn < MAXCHARS && (who->player == nr || nr == 0) && (who->flags & (CF_PLAYER)) &&
        !(who->flags & CF_CCP)) {
        if (reason == LO_EXIT) {
            chlog(cn, "Punished for leaving the game by means of F12");

            who.log(0, " \n");
            who.log(0, "You are being punished for leaving the game without entering a tavern:\n");
            who.log(0, " \n");
            who.log(0, "You have been hit by a demon. You lost %d HP.\n", who->hp[5] * 8 / 10);
            who->a_hp -= who->hp[5] * 800;
            if (who->a_hp < 500) {
                who.log(0, "The demon killed you.\n");
                who.log(0, " \n");
                who.die(Character());
            } else {
                who.log(0, " \n");
                if (who->gold / 10 > 0) {
                    who.log(0, "A demon grabs your purse and removes %dG, %dS.\n", (who->gold / 10) / 100,
                            (who->gold / 10) % 100);
                }
                who->gold -= who->gold / 10;
                if ((in = who->citem) && (in & 0x80000000)) {
                    who.log(0, "The demon also takes the money in your hand.\n");
                    who->citem = 0;
                }
            }
            game().map.area_log(who, Character(), who->x, who->y, 2,
                                "%s left the game without saying goodbye and was punished by the gods.\n", who->name);
        }

        if (Tile(who->x + who->y * MAPX)->ch == (unsigned int)cn) {
            Tile(who->x + who->y * MAPX)->ch = 0;
            if (who->light) {
                game().map.add_light(who->x, who->y, -who->light);
            }
        }
        if (Tile(who->tox + who->toy * MAPX)->to_ch == (unsigned int)cn) {
            Tile(who->tox + who->toy * MAPX)->to_ch = 0;
        }
        who.forget_as_enemy();

        if (reason == LO_IDLE || reason == LO_SHUTDOWN || reason == 0) // give lag scroll to player
        {
            if (abs(who->x - who->temple_x) + abs(who->y - who->temple_y) > 10 &&
                !(Tile(who->x + who->y * MAPX)->flags & MF_NOLAG)) {
                in = Item::create(IT_LAGSCROLL).nr();
                Item(in)->data[IDD_TSCROLL_X] = who->x;
                Item(in)->data[IDD_TSCROLL_Y] = who->y;
                Item(in)->data[IDD_TSCROLL_LAGTIME] = globals()->ticker;
                if (in) {
                    who.take(Item(in));
                }
            }
        }

        who->x = who->y = who->tox = who->toy = who->frx = who->fry = 0;

        who->player = 0;
        who->status = 0;
        who->status2 = 0;
        who->dir = 1;
        who->escape_timer = 0;
        for (n = 0; n < 4; n++) {
            who->enemy[n] = 0;
        }
        who->attack_cn = 0;
        who->skill_nr = 0;
        who->goto_x = 0;
        who->use_nr = 0;
        who->misc_action = 0;
        who->stunned = 0;
        who->retry = 0;
        for (n = 0; n < 13; n++) // reset afk, group and follow
        {
            if (n == 11) {
                continue; // leave fightback set
            }
            who->data[n] = 0;
        }
        who->data[CHD_QUEUEDSPELLS] = 0;

        who->used = USE_NONACTIVE;
        who->logout_date = merc_time();

        who->flags |= CF_SAVEME;

        if (who.is_building()) {
            god_build(Character(cn), 0);
        }

        game().announcer.announce(who, Character(), "%s left the game.\n", who->name);
        storage().player_logout(cn);
    }

    if (nr && reason && reason != LO_USURP) {
        buf[0] = SV_EXIT;
        put_u32(buf + 1, reason);
        if (game().net.connection(nr).state == LoginState::normal) {
            xsend(nr, buf, 16);
        } else {
            csend(nr, buf, 16);
        }

        leave(nr);
    }
}

void LoginFlow::step(Connection &c) const
{
    if (globals()->ticker - c.lasttick > TICKS * 15 && c.state == LoginState::exit) {
        close(c.sock);
        plog(c.nr(), "Connection closed (LoginState::exit)");
        c.sock = 0;
        deflateEnd(&c.zs);
    }

    if (globals()->ticker - c.lasttick > TICKS * 60) {
        plog(c.nr(), "Idle timeout");
        log_out(Character(0), c.nr(), LO_IDLE);
    }

    switch (c.state) {
    case LoginState::newlogin:
        create_character(c);
        break;
    case LoginState::login:
        log_in(c);
        break;

    case LoginState::newcap:
        if (globals()->ticker - c.lasttick > TICKS * 10) {
            c.state = LoginState::newlogin;
        }
        break;
    case LoginState::cap:
        if (globals()->ticker - c.lasttick > TICKS * 10) {
            c.state = LoginState::login;
        }
        break;

    case LoginState::new_challenge:
    case LoginState::login_challenge:
    case LoginState::connect:
        break;
    case LoginState::exit:
        break;

    default:
        plog(c.nr(), "UNKNOWN ST: %d", (int)c.state);
        break;
    }
}

#define CAP (globals()->cap)

void LoginFlow::set_limit(Character who, int limit) const
{
    if (!limit) {
        globals()->flags &= ~GF_CAP;
        who.log(2, "Removed cap, old setting was at %d\n", CAP);
    } else {
        globals()->flags |= GF_CAP;
        globals()->cap = limit;
        who.log(2, "Enabled cap, setting to %d\n", CAP);
    }
}

int LoginFlow::queue_place(Character who, Connection &c) const
{
    int cn = who.nr();
    int n, place, qsize = 0;

    if (!(globals()->flags & GF_CAP)) {
        return 0; // no cap if feature is turned off
    }
    if (cn && (who->flags & (CF_GOD))) {
        return 0; // always allow gods to come in all the time
    }
    if (cn) {
        for (n = 1; n < MAXCHARS; n++) // find body for possible grave retrieval
        {
            if (!Character(n)->used) {
                continue;
            }
            if (!(Character(n)->flags & CF_BODY)) {
                continue;
            }

            if (Character(n)->data[CHD_CORPSEOWNER] == cn) {
                return 0; // always allow corpse retrieval
            }
        }
    }

    c.prio += 10;

    if (cn && (who->flags & CF_IMP)) {
        c.prio += 25;
    }; // imps are preferred a lot

    if (cn && (who->flags & CF_STAFF)) {
        c.prio += 10;
    }; // staff is preferred

    if (cn && (who->flags & CF_GOLDEN)) {
        c.prio += 10; // golden list players are preferred
    }
    if (cn && (who->flags & CF_BLACK)) {
        c.prio -= 5; // not blacklisted player get disadvantage
    }
    for (n = place = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (n == c.nr()) {
            continue;
        }
        if (game().net.connection(n).state == LoginState::normal ||
            game().net.connection(n).state == LoginState::exit) {
            continue;
        }
        if (game().net.connection(n).prio >= c.prio) {
            place++;
        }
        qsize++;
    }

    globals()->queuesize = qsize + globals()->players_online - CAP;

    if (globals()->players_online + place <= CAP) {
        return 0;
    }

    return place;
}

void LoginFlow::leave(int nr) const
{
    int cn;

    game().net.connection(nr).state = LoginState::exit;
    game().net.connection(nr).lasttick = globals()->ticker;

    cn = game().net.connection(nr).usnr;
    if (cn && cn > 0 && cn < MAXCHARS && Character(cn)->player == nr) {
        Character(cn)->player = 0;
    }
}
