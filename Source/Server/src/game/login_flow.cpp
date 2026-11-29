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
    c.lasttick = world.globals->ticker;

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
    c.lasttick = world.globals->ticker;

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
        c.lasttick = world.globals->ticker;
        break;
    case LoginState::login_challenge:
        c.state = LoginState::login;
        c.lasttick = world.globals->ticker;
        break;
    case LoginState::challenge:
        c.state = LoginState::normal;
        c.lasttick = world.globals->ticker;
        c.ltick = 0;
        break;
    default:
        plog(c.nr(), "Challenge reply at unexpected state");
    }

    plog(c.nr(), "Challenge ok");
}

void LoginFlow::check_idle(Connection &c) const
{
    if (world.globals->ticker - c.lasttick > TICKS * 60) {
        plog(c.nr(), "Idle too long (protocol level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
    if (c.state == LoginState::exit) {
        return;
    }

    if (world.globals->ticker - c.lasttick2 > TICKS * 60 * 15) {
        plog(c.nr(), "Idle too long (player level)");
        log_out(Character(c.usnr), c.nr(), LO_IDLE);
    }
}

void char_add_net(int cn, unsigned int net)
{
    int n, m;

    for (n = 80; n < 89; n++) {
        if ((world.chars[cn].data[n] & 0x00ffffff) == (net & 0x00ffffff)) {
            break;
        }
    }

    for (m = n; m > 80; m--) {
        world.chars[cn].data[m] = world.chars[cn].data[m - 1];
    }

    world.chars[cn].data[CHD_NET1ST] = net;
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
        c.lasttick = world.globals->ticker;
        c.lasttick2 = world.globals->ticker;
        return;
    }
    temp = c.race;
    if (temp != CT_MERCENARY_M && temp != CT_TEMPLAR_M && temp != CT_HARAKIM_M && temp != CT_MERCENARY_F &&
        temp != CT_TEMPLAR_F && temp != CT_HARAKIM_F) {
        temp = 2;
    }

    cn = Character::create(temp, 1).nr();
    world.chars[cn].player = c.nr();

    world.chars[cn].temple_x = world.chars[cn].tavern_x = HOME_MERCENARY_X;
    world.chars[cn].temple_y = world.chars[cn].tavern_y = HOME_MERCENARY_Y;

    world.chars[cn].points = 0;
    world.chars[cn].points_tot = 0;
    world.chars[cn].luck = 205;

    world.globals->players_created++;

    if (!Character(cn).place_near(world.chars[cn].temple_x, world.chars[cn].temple_y, world.chars[cn].temple_x,
                                  world.chars[cn].temple_y)) {
        if (!Character(cn).place_near(world.chars[cn].temple_x + 3, world.chars[cn].temple_y, world.chars[cn].temple_x,
                                      world.chars[cn].temple_y)) {
            if (!Character(cn).place_near(world.chars[cn].temple_x, world.chars[cn].temple_y + 3,
                                          world.chars[cn].temple_x, world.chars[cn].temple_y)) {
                plog(c.nr(), "plr_newlogin(): could not drop new character");
                log_out(Character(cn), c.nr(), LO_NOROOM);
                world.chars[cn].used = 0;
                return;
            }
        }
    }

    world.chars[cn].creation_date = merc_time();
    world.chars[cn].login_date = merc_time();
    world.chars[cn].flags |= CF_NEWUSER | CF_PLAYER;
    world.chars[cn].addr = c.addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].mode = 1;
    Character(cn).update();

    c.usnr = cn;
    c.pass1 = world.chars[cn].pass1;
    c.pass2 = world.chars[cn].pass2;

    buf[0] = SV_NEWPLAYER;
    put_u32(buf + 1, cn);
    put_u32(buf + 5, world.chars[cn].pass1);
    put_u32(buf + 9, world.chars[cn].pass2);
    put_u8(buf + 13, VERSION & 255);
    put_u8(buf + 14, (VERSION >> 8) & 255);
    put_u8(buf + 15, VERSION >> 16);
    csend(c.nr(), buf, 16);

    c.state = LoginState::normal;
    c.lasttick = world.globals->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    plog(c.nr(), "Created new character");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (c.passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, c.passwd);
    }

    // do_staff_log(2,"New player %s entered the game!\n",world.chars[cn].name);
    game().announcer.announce(Character(cn), Character(), "A new player has entered the game.\n");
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

    // legacy quirk, kept on purpose: only pass1 is checked. The original
    // compared world.chars[cn].pass2 with itself (always equal), so pass2 never counted.
    if (world.chars[cn].pass1 != c.pass1) {
        plog(c.nr(), "Login as %s denied (pass1/pass2)", world.chars[cn].name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }
    if ((world.chars[cn].flags & CF_PASSWD) && strcmp(world.chars[cn].passwd, c.passwd)) {
        plog(c.nr(), "Login as %s denied (password)", world.chars[cn].name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used == USE_EMPTY) {
        plog(c.nr(), "Login as %s denied (deleted)", world.chars[cn].name);
        log_out(Character(0), c.nr(), LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used != USE_NONACTIVE && !(world.chars[cn].flags & CF_CCP)) {
        plog(c.nr(), "Login as %s who is already active", world.chars[cn].name);
        log_out(Character(cn), world.chars[cn].player, LO_IDLE);
    }

    if (world.chars[cn].flags & CF_KICKED) {
        plog(c.nr(), "Login as %s denied (kicked)", world.chars[cn].name);
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if (!(world.chars[cn].flags & (CF_GOLDEN | CF_GOD)) && game().bans.is_banned(c.addr)) {
        chlog(cn, "Banned, sent away");
        log_out(Character(0), c.nr(), LO_KICKED);
        return;
    }

    if ((tmp = queue_place(Character(cn), c))) {
        chlog(cn, "Reached player cap, returned queue place %d, prio=%d", tmp, c.prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, c.prio);
        csend(c.nr(), buf, 16);

        c.state = LoginState::cap;
        c.lasttick = world.globals->ticker;
        c.lasttick2 = world.globals->ticker;
        return;
    }

    world.chars[cn].player = c.nr();

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        world.chars[cn].flags |= CF_INVISIBLE;
    }

    c.state = LoginState::normal;
    c.lasttick = world.globals->ticker;
    c.ltick = 0;
    c.ticker_started = 1;

    buf[0] = SV_LOGIN_OK;
    put_u32(buf + 1, VERSION);
    csend(c.nr(), buf, 16);

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(c.nr(), buf, 2);

    world.chars[cn].used = USE_ACTIVE;
    world.chars[cn].login_date = merc_time();
    world.chars[cn].addr = c.addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].current_online_time = 0;

    c.cpl.mode = -1; // "impossible" client default will force change

    if (!(world.chars[cn].flags & CF_CCP)) {
        if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y, world.chars[cn].tavern_x,
                                      world.chars[cn].tavern_y)) {
            if (!Character(cn).place_near(world.chars[cn].tavern_x + 3, world.chars[cn].tavern_y,
                                          world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y + 3,
                                              world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                    plog(c.nr(), "plr_login(): could not drop new character");
                    log_out(Character(cn), c.nr(), LO_NOROOM);
                    return;
                }
            }
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].spell[n])) {
            if (world.items[in].temp == SK_RECALL) {
                world.items[in].used = 0;
                world.chars[cn].spell[n] = 0;
                chlog(cn, "CHEATER: removed active teleport");
            }
        }
    }

    Character(cn).update();
    world.chars[cn].tavern_x = world.chars[cn].temple_x;
    world.chars[cn].tavern_y = world.chars[cn].temple_y;

    plog(c.nr(), "Login successful");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (c.passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, c.passwd);
    }

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        Character(cn).log(0, "Remember, you are invisible!\n");
    }

    game().announcer.announce(Character(cn), Character(), "%s entered the game.\n", world.chars[cn].name);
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

    if (cn > 0 && cn < MAXCHARS && (world.chars[cn].player == nr || nr == 0) && (world.chars[cn].flags & CF_USURP)) {
        world.chars[cn].flags &= ~(CF_CCP | CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
        co = world.chars[cn].data[CHD_USURP];
        log_out(Character(co), 0, LO_SHUTDOWN);
    }

    if (cn > 0 && cn < MAXCHARS && (world.chars[cn].player == nr || nr == 0) && (world.chars[cn].flags & (CF_PLAYER)) &&
        !(world.chars[cn].flags & CF_CCP)) {
        if (reason == LO_EXIT) {
            chlog(cn, "Punished for leaving the game by means of F12");

            Character(cn).log(0, " \n");
            Character(cn).log(0, "You are being punished for leaving the game without entering a tavern:\n");
            Character(cn).log(0, " \n");
            Character(cn).log(0, "You have been hit by a demon. You lost %d HP.\n", world.chars[cn].hp[5] * 8 / 10);
            world.chars[cn].a_hp -= world.chars[cn].hp[5] * 800;
            if (world.chars[cn].a_hp < 500) {
                Character(cn).log(0, "The demon killed you.\n");
                Character(cn).log(0, " \n");
                Character(cn).die(Character());
            } else {
                Character(cn).log(0, " \n");
                if (world.chars[cn].gold / 10 > 0) {
                    Character(cn).log(0, "A demon grabs your purse and removes %dG, %dS.\n",
                                      (world.chars[cn].gold / 10) / 100, (world.chars[cn].gold / 10) % 100);
                }
                world.chars[cn].gold -= world.chars[cn].gold / 10;
                if ((in = world.chars[cn].citem) && (in & 0x80000000)) {
                    Character(cn).log(0, "The demon also takes the money in your hand.\n");
                    world.chars[cn].citem = 0;
                }
            }
            game().map.area_log(Character(cn), Character(), world.chars[cn].x, world.chars[cn].y, 2,
                                "%s left the game without saying goodbye and was punished by the gods.\n",
                                world.chars[cn].name);
        }

        if (world.map[world.chars[cn].x + world.chars[cn].y * MAPX].ch == (unsigned int)cn) {
            world.map[world.chars[cn].x + world.chars[cn].y * MAPX].ch = 0;
            if (world.chars[cn].light) {
                game().map.add_light(world.chars[cn].x, world.chars[cn].y, -world.chars[cn].light);
            }
        }
        if (world.map[world.chars[cn].tox + world.chars[cn].toy * MAPX].to_ch == (unsigned int)cn) {
            world.map[world.chars[cn].tox + world.chars[cn].toy * MAPX].to_ch = 0;
        }
        Character(cn).forget_as_enemy();

        if (reason == LO_IDLE || reason == LO_SHUTDOWN || reason == 0) // give lag scroll to player
        {
            if (abs(world.chars[cn].x - world.chars[cn].temple_x) + abs(world.chars[cn].y - world.chars[cn].temple_y) >
                        10 &&
                !(world.map[world.chars[cn].x + world.chars[cn].y * MAPX].flags & MF_NOLAG)) {
                in = Item::create(IT_LAGSCROLL).nr();
                world.items[in].data[IDD_TSCROLL_X] = world.chars[cn].x;
                world.items[in].data[IDD_TSCROLL_Y] = world.chars[cn].y;
                world.items[in].data[IDD_TSCROLL_LAGTIME] = world.globals->ticker;
                if (in) {
                    Character(cn).take(Item(in));
                }
            }
        }

        world.chars[cn].x = world.chars[cn].y = world.chars[cn].tox = world.chars[cn].toy = world.chars[cn].frx =
                world.chars[cn].fry = 0;

        world.chars[cn].player = 0;
        world.chars[cn].status = 0;
        world.chars[cn].status2 = 0;
        world.chars[cn].dir = 1;
        world.chars[cn].escape_timer = 0;
        for (n = 0; n < 4; n++) {
            world.chars[cn].enemy[n] = 0;
        }
        world.chars[cn].attack_cn = 0;
        world.chars[cn].skill_nr = 0;
        world.chars[cn].goto_x = 0;
        world.chars[cn].use_nr = 0;
        world.chars[cn].misc_action = 0;
        world.chars[cn].stunned = 0;
        world.chars[cn].retry = 0;
        for (n = 0; n < 13; n++) // reset afk, group and follow
        {
            if (n == 11) {
                continue; // leave fightback set
            }
            world.chars[cn].data[n] = 0;
        }
        world.chars[cn].data[CHD_QUEUEDSPELLS] = 0;

        world.chars[cn].used = USE_NONACTIVE;
        world.chars[cn].logout_date = merc_time();

        world.chars[cn].flags |= CF_SAVEME;

        if (Character(cn).is_building()) {
            god_build(cn, 0);
        }

        game().announcer.announce(Character(cn), Character(), "%s left the game.\n", world.chars[cn].name);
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
    if (world.globals->ticker - c.lasttick > TICKS * 15 && c.state == LoginState::exit) {
        close(c.sock);
        plog(c.nr(), "Connection closed (LoginState::exit)");
        c.sock = 0;
        deflateEnd(&c.zs);
    }

    if (world.globals->ticker - c.lasttick > TICKS * 60) {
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
        if (world.globals->ticker - c.lasttick > TICKS * 10) {
            c.state = LoginState::newlogin;
        }
        break;
    case LoginState::cap:
        if (world.globals->ticker - c.lasttick > TICKS * 10) {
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

#define CAP (world.globals->cap)

void LoginFlow::set_limit(Character who, int limit) const
{
    if (!limit) {
        world.globals->flags &= ~GF_CAP;
        who.log(2, "Removed cap, old setting was at %d\n", CAP);
    } else {
        world.globals->flags |= GF_CAP;
        world.globals->cap = limit;
        who.log(2, "Enabled cap, setting to %d\n", CAP);
    }
}

int LoginFlow::queue_place(Character who, Connection &c) const
{
    int cn = who.nr();
    int n, place, qsize = 0;

    if (!(world.globals->flags & GF_CAP)) {
        return 0; // no cap if feature is turned off
    }
    if (cn && (world.chars[cn].flags & (CF_GOD))) {
        return 0; // always allow gods to come in all the time
    }
    if (cn) {
        for (n = 1; n < MAXCHARS; n++) // find body for possible grave retrieval
        {
            if (!world.chars[n].used) {
                continue;
            }
            if (!(world.chars[n].flags & CF_BODY)) {
                continue;
            }

            if (world.chars[n].data[CHD_CORPSEOWNER] == cn) {
                return 0; // always allow corpse retrieval
            }
        }
    }

    c.prio += 10;

    if (cn && (world.chars[cn].flags & CF_IMP)) {
        c.prio += 25;
    }; // imps are preferred a lot

    if (cn && (world.chars[cn].flags & CF_STAFF)) {
        c.prio += 10;
    }; // staff is preferred

    if (cn && (world.chars[cn].flags & CF_GOLDEN)) {
        c.prio += 10; // golden list players are preferred
    }
    if (cn && (world.chars[cn].flags & CF_BLACK)) {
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

    world.globals->queuesize = qsize + world.globals->players_online - CAP;

    if (world.globals->players_online + place <= CAP) {
        return 0;
    }

    return place;
}

void LoginFlow::leave(int nr) const
{
    int cn;

    game().net.connection(nr).state = LoginState::exit;
    game().net.connection(nr).lasttick = world.globals->ticker;

    cn = game().net.connection(nr).usnr;
    if (cn && cn > 0 && cn < MAXCHARS && world.chars[cn].player == nr) {
        world.chars[cn].player = 0;
    }
}
