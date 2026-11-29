/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifdef ONLINE
#include <crypt.h>
#endif

#include "app/game.h"
#include "core/server.h"
#include "storage/storage.h"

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

void plr_challenge_newlogin(int nr)
{
    unsigned char buf[16] = {};
    int tmp;

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    player[nr].challenge = tmp;
    player[nr].state = LoginState::new_challenge;
    player[nr].lasttick = world.globals->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(nr, buf, 16);

    game().motd.send(nr);
}

void plr_challenge_login(int nr)
{
    unsigned char buf[16] = {};
    int tmp, cn;

    plog(nr, "challenge_login");

    tmp = RANDOM(0x3fffffff);
    if (tmp == 0) {
        tmp = 42;
    }

    player[nr].challenge = tmp;
    player[nr].state = LoginState::login_challenge;
    player[nr].lasttick = world.globals->ticker;

    buf[0] = SV_CHALLENGE;
    put_u32(buf + 1, tmp);

    csend(nr, buf, 16);

    cn = get_u32(player[nr].inbuf + 1);
    if (cn < 1 || cn >= MAXCHARS) {
        plog(nr, "sent wrong cn %d in challenge login", cn);
        plr_logout(0, nr, LO_CHALLENGE);
        return;
    }
    player[nr].usnr = cn;
    player[nr].pass1 = get_u32(player[nr].inbuf + 5);
    player[nr].pass2 = get_u32(player[nr].inbuf + 9);

    game().motd.send(nr);
}

void plr_challenge(int nr)
{
    unsigned int tmp;

    tmp = get_u32(player[nr].inbuf + 1);
    player[nr].version = get_u32(player[nr].inbuf + 5);
    player[nr].race = get_u32(player[nr].inbuf + 9);

    if (tmp != xcrypt(player[nr].challenge)) {
        plog(nr, "Challenge failed");
        plr_logout(player[nr].usnr, nr, LO_CHALLENGE);
        return;
    }
    switch (player[nr].state) {
    case LoginState::new_challenge:
        player[nr].state = LoginState::newlogin;
        player[nr].lasttick = world.globals->ticker;
        break;
    case LoginState::login_challenge:
        player[nr].state = LoginState::login;
        player[nr].lasttick = world.globals->ticker;
        break;
    case LoginState::challenge:
        player[nr].state = LoginState::normal;
        player[nr].lasttick = world.globals->ticker;
        player[nr].ltick = 0;
        break;
    default:
        plog(nr, "Challenge reply at unexpected state");
    }

    plog(nr, "Challenge ok");
}

void plr_idle(int nr)
{
    if (world.globals->ticker - player[nr].lasttick > TICKS * 60) {
        plog(nr, "Idle too long (protocol level)");
        plr_logout(player[nr].usnr, nr, LO_IDLE);
    }
    if (player[nr].state == LoginState::exit) {
        return;
    }

    if (world.globals->ticker - player[nr].lasttick2 > TICKS * 60 * 15) {
        plog(nr, "Idle too long (player level)");
        plr_logout(player[nr].usnr, nr, LO_IDLE);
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

void plr_newlogin(int nr)
{
    int cn, temp, tmp;
    unsigned char buf[16] = {};

    if (player[nr].version < MINVERSION) {
        plog(nr, "Client too old (%X). Logout demanded", player[nr].version);
        plr_logout(0, nr, LO_VERSION);
        return;
    }
    if (game().bans.is_banned(player[nr].addr)) {
        plog(nr, "Banned, sent away");
        plr_logout(0, nr, LO_KICKED);
        return;
    }
    if ((tmp = cap(0, nr))) {
        plog(nr, "Reached player cap, returned queue place %d, prio=%d", tmp, player[nr].prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, player[nr].prio);
        csend(nr, buf, 16);

        player[nr].state = LoginState::newcap;
        player[nr].lasttick = world.globals->ticker;
        player[nr].lasttick2 = world.globals->ticker;
        return;
    }
    temp = player[nr].race;
    if (temp != CT_MERCENARY_M && temp != CT_TEMPLAR_M && temp != CT_HARAKIM_M && temp != CT_MERCENARY_F &&
        temp != CT_TEMPLAR_F && temp != CT_HARAKIM_F) {
        temp = 2;
    }

    cn = Character::create(temp, 1).nr();
    world.chars[cn].player = nr;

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
                plog(nr, "plr_newlogin(): could not drop new character");
                plr_logout(cn, nr, LO_NOROOM);
                world.chars[cn].used = 0;
                return;
            }
        }
    }

    world.chars[cn].creation_date = merc_time();
    world.chars[cn].login_date = merc_time();
    world.chars[cn].flags |= CF_NEWUSER | CF_PLAYER;
    world.chars[cn].addr = player[nr].addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].mode = 1;
    Character(cn).update();

    player[nr].usnr = cn;
    player[nr].pass1 = world.chars[cn].pass1;
    player[nr].pass2 = world.chars[cn].pass2;

    buf[0] = SV_NEWPLAYER;
    put_u32(buf + 1, cn);
    put_u32(buf + 5, world.chars[cn].pass1);
    put_u32(buf + 9, world.chars[cn].pass2);
    put_u8(buf + 13, VERSION & 255);
    put_u8(buf + 14, (VERSION >> 8) & 255);
    put_u8(buf + 15, VERSION >> 16);
    csend(nr, buf, 16);

    player[nr].state = LoginState::normal;
    player[nr].lasttick = world.globals->ticker;
    player[nr].ltick = 0;
    player[nr].ticker_started = 1;

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(nr, buf, 2);

    plog(nr, "Created new character");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (player[nr].passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, player[nr].passwd);
    }

    // do_staff_log(2,"New player %s entered the game!\n",world.chars[cn].name);
    game().announcer.announce(Character(cn), Character(), "A new player has entered the game.\n");
    storage().player_login(cn);
}

void plr_login(int nr)
{
    int cn, tmp, in, n;
    unsigned char buf[16] = {};

    if (player[nr].version < MINVERSION) {
        plog(nr, "Client too old (%X). Logout demanded", player[nr].version);
        plr_logout(0, nr, LO_VERSION);
        return;
    }

    cn = player[nr].usnr;

    if (cn <= 0 || cn >= MAXCHARS) {
        plog(nr, "Login as %d denied (illegal cn)", cn);
        plr_logout(0, nr, LO_PARAMS);
        return;
    }

    // legacy quirk, kept on purpose: only pass1 is checked. The original
    // compared world.chars[cn].pass2 with itself (always equal), so pass2 never counted.
    if (world.chars[cn].pass1 != player[nr].pass1) {
        plog(nr, "Login as %s denied (pass1/pass2)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }
    if ((world.chars[cn].flags & CF_PASSWD) && strcmp(world.chars[cn].passwd, player[nr].passwd)) {
        plog(nr, "Login as %s denied (password)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used == USE_EMPTY) {
        plog(nr, "Login as %s denied (deleted)", world.chars[cn].name);
        plr_logout(0, nr, LO_PASSWORD);
        return;
    }

    if (world.chars[cn].used != USE_NONACTIVE && !(world.chars[cn].flags & CF_CCP)) {
        plog(nr, "Login as %s who is already active", world.chars[cn].name);
        plr_logout(cn, world.chars[cn].player, LO_IDLE);
    }

    if (world.chars[cn].flags & CF_KICKED) {
        plog(nr, "Login as %s denied (kicked)", world.chars[cn].name);
        plr_logout(0, nr, LO_KICKED);
        return;
    }

    if (!(world.chars[cn].flags & (CF_GOLDEN | CF_GOD)) && game().bans.is_banned(player[nr].addr)) {
        chlog(cn, "Banned, sent away");
        plr_logout(0, nr, LO_KICKED);
        return;
    }

    if ((tmp = cap(cn, nr))) {
        chlog(cn, "Reached player cap, returned queue place %d, prio=%d", tmp, player[nr].prio);

        buf[0] = SV_CAP;
        put_u32(buf + 1, tmp);
        put_u32(buf + 5, player[nr].prio);
        csend(nr, buf, 16);

        player[nr].state = LoginState::cap;
        player[nr].lasttick = world.globals->ticker;
        player[nr].lasttick2 = world.globals->ticker;
        return;
    }

    world.chars[cn].player = nr;

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        world.chars[cn].flags |= CF_INVISIBLE;
    }

    player[nr].state = LoginState::normal;
    player[nr].lasttick = world.globals->ticker;
    player[nr].ltick = 0;
    player[nr].ticker_started = 1;

    buf[0] = SV_LOGIN_OK;
    put_u32(buf + 1, VERSION);
    csend(nr, buf, 16);

    buf[0] = SV_TICK;
    put_u8(buf + 1, (unsigned char)game().tick_counters.cycle());
    xsend(nr, buf, 2);

    world.chars[cn].used = USE_ACTIVE;
    world.chars[cn].login_date = merc_time();
    world.chars[cn].addr = player[nr].addr;
    char_add_net(cn, world.chars[cn].addr);
    world.chars[cn].current_online_time = 0;

    player[nr].cpl.mode = -1; // "impossible" client default will force change

    if (!(world.chars[cn].flags & CF_CCP)) {
        if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y, world.chars[cn].tavern_x,
                                      world.chars[cn].tavern_y)) {
            if (!Character(cn).place_near(world.chars[cn].tavern_x + 3, world.chars[cn].tavern_y,
                                          world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                if (!Character(cn).place_near(world.chars[cn].tavern_x, world.chars[cn].tavern_y + 3,
                                              world.chars[cn].tavern_x, world.chars[cn].tavern_y)) {
                    plog(nr, "plr_login(): could not drop new character");
                    plr_logout(cn, nr, LO_NOROOM);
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

    plog(nr, "Login successful");

    Character(cn).log(1, "%s", intro_msg1);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg2);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg3);
    Character(cn).log(1, " \n");
    Character(cn).log(1, "%s", intro_msg4);
    Character(cn).log(1, " \n");

    if (player[nr].passwd[0] && !(world.chars[cn].flags & CF_PASSWD)) {
        god_change_pass(cn, cn, player[nr].passwd);
    }

    if (!(world.chars[cn].flags & CF_CCP) && (world.chars[cn].flags & CF_GOD)) {
        Character(cn).log(0, "Remember, you are invisible!\n");
    }

    game().announcer.announce(Character(cn), Character(), "%s entered the game.\n", world.chars[cn].name);
    storage().player_login(cn);
}

void plr_logout(int cn, int nr, int reason)
{
    int n, in, co;
    unsigned char buf[16] = {};

    if (nr < 0 || nr >= MAXPLAYER) {
        nr = 0;
    }

    if (cn > 0 && cn < MAXCHARS && (world.chars[cn].player == nr || nr == 0) && (world.chars[cn].flags & CF_USURP)) {
        world.chars[cn].flags &= ~(CF_CCP | CF_USURP | CF_STAFF | CF_IMMORTAL | CF_GOD | CF_CREATOR);
        co = world.chars[cn].data[CHD_USURP];
        plr_logout(co, 0, LO_SHUTDOWN);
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

        if (IS_BUILDING(cn)) {
            god_build(cn, 0);
        }

        game().announcer.announce(Character(cn), Character(), "%s left the game.\n", world.chars[cn].name);
        storage().player_logout(cn);
    }

    if (nr && reason && reason != LO_USURP) {
        buf[0] = SV_EXIT;
        put_u32(buf + 1, reason);
        if (player[nr].state == LoginState::normal) {
            xsend(nr, buf, 16);
        } else {
            csend(nr, buf, 16);
        }

        player_exit(nr);
    }
}

void plr_state(int nr)
{
    if (world.globals->ticker - player[nr].lasttick > TICKS * 15 && player[nr].state == LoginState::exit) {
        close(player[nr].sock);
        plog(nr, "Connection closed (LoginState::exit)");
        player[nr].sock = 0;
        deflateEnd(&player[nr].zs);
    }

    if (world.globals->ticker - player[nr].lasttick > TICKS * 60) {
        plog(nr, "Idle timeout");
        plr_logout(0, nr, LO_IDLE);
    }

    switch (player[nr].state) {
    case LoginState::newlogin:
        plr_newlogin(nr);
        break;
    case LoginState::login:
        plr_login(nr);
        break;

    case LoginState::newcap:
        if (world.globals->ticker - player[nr].lasttick > TICKS * 10) {
            player[nr].state = LoginState::newlogin;
        }
        break;
    case LoginState::cap:
        if (world.globals->ticker - player[nr].lasttick > TICKS * 10) {
            player[nr].state = LoginState::login;
        }
        break;

    case LoginState::new_challenge:
    case LoginState::login_challenge:
    case LoginState::connect:
        break;
    case LoginState::exit:
        break;

    default:
        plog(nr, "UNKNOWN ST: %d", (int)player[nr].state);
        break;
    }
}

void char_play_sound(int cn, int sound, int vol, int pan)
{
    unsigned char buf[16] = {};
    int nr;

    nr = world.chars[cn].player;

    if (!nr) {
        return;
    }

    buf[0] = SV_PLAYSOUND;
    put_s32(buf + 1, sound);
    put_s32(buf + 5, vol);
    put_s32(buf + 9, pan);

    xsend(nr, buf, 13);
}

void stone_gc(int cn, int mode)
{
    int co;

    if (!(world.chars[cn].flags & CF_PLAYER)) {
        return;
    }
    if (!(co = world.chars[cn].data[CHD_COMPANION])) {
        return;
    }
    if (!IS_ACTIVECHAR(co)) {
        return;
    }
    if (world.chars[co].data[CHD_MASTER] != cn) {
        return;
    }
    if (mode) {
        world.chars[co].flags |= CF_STONED;
    } else {
        world.chars[co].flags &= ~CF_STONED;
    }
}

void plr_tick(int nr)
{
    int cn;

    player[nr].ltick++;

    if (player[nr].state == LoginState::normal) {
        cn = player[nr].usnr;

        if (cn && world.chars[cn].data[CHD_LAG] && (world.chars[cn].flags & CF_PLAYER)) {
            if (player[nr].ltick > player[nr].rtick + world.chars[cn].data[CHD_LAG] &&
                !(world.chars[cn].flags & CF_STONED)) {
                chlog(cn, "Turned to stone due to lag (%.2fs)", (player[nr].ltick - player[nr].rtick) / 18.0);
                world.chars[cn].flags |= CF_STONED;
                stone_gc(cn, 1);
            } else if (player[nr].ltick < player[nr].rtick + world.chars[cn].data[CHD_LAG] - TICKS &&
                       (world.chars[cn].flags & CF_STONED)) {
                chlog(cn, "Unstoned, lag is gone");
                world.chars[cn].flags &= ~CF_STONED;
                stone_gc(cn, 0);
            }
        }
    }
}

int check_valid(int cn)
{
    int n, in;

    if (world.chars[cn].x < 1 || world.chars[cn].y < 1 || world.chars[cn].x > MAPX - 2 ||
        world.chars[cn].y > MAPY - 2) {
        chlog(cn, "Killed character %s (%d) for invalid data", world.chars[cn].name, cn);
        Character(cn).die(Character());
        return 0;
    }

    n = world.chars[cn].x + world.chars[cn].y * MAPX;
    if (world.map[n].ch != (unsigned int)cn) {
        chlog(cn, "Not on map (%d)!", world.map[n].ch);
        if (world.map[n].ch) {
            chlog(cn, "drop=%d", Character(cn).place_near(900, 900, 900, 900));
        } else {
            world.map[n].ch = cn;
        }
    }

    if (IS_BUILDING(cn)) {
        return 1;
    }

    for (n = 0; n < 40; n++) {
        if ((in = world.chars[cn].item[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used, cn,
                     world.chars[cn].name);
                world.chars[cn].item[n] = 0;
            }
        }
    }

    for (n = 0; n < 62; n++) {
        if ((in = world.chars[cn].depot[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset depot item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used,
                     cn, world.chars[cn].name);
                world.chars[cn].depot[n] = 0;
            }
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in = world.chars[cn].worn[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset worn item %d (%s,%d) from char %d (%s)", in, world.items[in].name, world.items[in].used, cn,
                     world.chars[cn].name);
                world.chars[cn].worn[n] = 0;
            }
        }
        if ((in = world.chars[cn].spell[n]) != 0) {
            if (world.items[in].carried != cn || world.items[in].used != USE_ACTIVE) {
                xlog("Reset spell item %d (%s,%d,%d) from char %d (%s)", in, world.items[in].name,
                     world.items[in].carried, world.items[in].used, cn, world.chars[cn].name);
                world.chars[cn].spell[n] = 0;
            }
        }
    }

    if ((world.chars[cn].flags & CF_STONED) && !(world.chars[cn].flags & CF_PLAYER)) {
        int co;

        if (!(co = world.chars[cn].data[CHD_MASTER]) || !IS_ACTIVECHAR(co)) {
            world.chars[cn].flags &= ~CF_STONED;
            chlog(cn, "oops, stoned removed");
        }
    }

    return 1;
}

void check_expire(int cn)
{
    int erase = 0, t, week = 60 * 60 * 24 * 7, day = 60 * 60 * 24;

    t = merc_time();

    if (world.chars[cn].points_tot == 0) {
        if (world.chars[cn].login_date + 3 * day < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 10000) {
        if (world.chars[cn].login_date + 1 * week < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 100000) {
        if (world.chars[cn].login_date + 2 * week < t) {
            erase = 1;
        }
    } else if (world.chars[cn].points_tot < 1000000) {
        if (world.chars[cn].login_date + 4 * week < t) {
            erase = 1;
        }
    } else {
        if (world.chars[cn].login_date + 6 * week < t) {
            erase = 1;
        }
    }
    if (erase) {
        xlog("Should have erased player %s, %d exp; however disabled during development", world.chars[cn].name,
             world.chars[cn].points_tot);
        //god_destroy_items(cn);
        //world.chars[cn].used=USE_EMPTY;
    }
}

int group_active(int cn)
{
    if ((world.chars[cn].flags & (CF_PLAYER | CF_USURP | CF_NOSLEEP)) && world.chars[cn].used == USE_ACTIVE) {
        return 1;
    }

    if (world.chars[cn].data[CHD_AWAKE]) {
        return 1;
    }

    return 0;
}

char *strnchr(char *ptr, char c, int len)
{
    while (len) {
        if (*ptr == c) {
            return ptr;
        }
        ptr++;
        len--;
    }
    return NULL;
}

/* ---- the tick, in phases (called in this order by tick()) ---- */

/* the game clock: ticker, uptime statistics, a player saved now and then */
static void tick_clock(int hour)
{
    world.globals->ticker++;
    world.globals->uptime++;

    world.globals->uptime_per_hour[hour]++;
}

/* send each playing (or leaving) client its tick, count who is online */
static void tick_send_ticks(int hour)
{
    int n, online = 0;

    // send tick to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state != LoginState::normal && player[n].state != LoginState::exit) {
            continue;
        }
        plr_tick(n);
        if (player[n].state == LoginState::normal) {
            online++;
        }
    }

    if (online > world.globals->max_online) {
        world.globals->max_online = online;
    }
    if (online > world.globals->max_online_per_hour[hour]) {
        world.globals->max_online_per_hour[hour] = online;
    }
}

/* read the clients' commands and translate them to character commands;
   timeouts */
static void tick_read_commands(void)
{
    int n;

    // check for player commands and translate to character commands, also does timeout checking
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        while (player[n].in_len >= 16) {
            game().client_commands.run(player[n]);
            player[n].in_len -= 16;
            memmove(player[n].inbuf, player[n].inbuf + 16, 240);
        }
        plr_idle(n);
    }
}

/* advance connections that are still logging in */
static void tick_logins(void)
{
    int n;

    // do login stuff
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state == LoginState::normal) {
            continue;
        }
        plr_state(n);
    }
}

/* send each playing client what changed: map and character */
static void tick_send_changes(void)
{
    int n;
    unsigned long long prof;

    // send changes to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!player[n].sock) {
            continue;
        }
        if (player[n].state != LoginState::normal) {
            continue;
        }
//#define SPEEDTEST
#ifdef SPEEDTEST
        {
            int zz;

            for (zz = 0; zz < 80; zz++) {
                prof = game().profiler.start();
                game().view.update(player[n]);
                game().profiler.stop(10, prof);
                prof = game().profiler.start();
                game().view.send_changes(player[n]);
                game().profiler.stop(11, prof);
            }
        }
#else
        prof = game().profiler.start();
        game().view.update(player[n]);
        game().profiler.stop(10, prof);
        prof = game().profiler.start();
        game().view.send_changes(player[n]);
        game().profiler.stop(11, prof);
#endif
    }
}

/* let the characters act (players' commands, NPC drivers), regenerate,
   expire, remove old bodies; character statistics */
static void tick_characters(int hour)
{
    int n, cnt, awake, body, plon;
    unsigned long long prof;

    // let characters act
    cnt = awake = body = plon = 0;

    if ((world.globals->ticker & 63) == 0) {
        world.chars[game().tick_counters.next_to_wake()].data[CHD_AWAKE] = TICKS * 60;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (world.chars[n].used == USE_EMPTY) {
            continue;
        }
        cnt++;

        if (world.chars[n].flags & CF_UPDATE) {
            Character(n).recompute();
            world.chars[n].flags &= ~CF_UPDATE;
        }

        if (world.chars[n].used == USE_NONACTIVE && (n & 1023) == (world.globals->ticker & 1023)) {
            check_expire(n);
        }
        if (world.chars[n].flags & CF_BODY) {
            if (!(world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_BODY_AGE]++ > TICKS * 60 * 30) {
                chlog(n, "removing lost body");
                Character(n).destroy_items();
                world.chars[n].used = USE_EMPTY;
                continue;
            }
            body++;
            continue;
        }

        if (world.chars[n].data[CHD_AWAKE] > 0) {
            world.chars[n].data[CHD_AWAKE]--; // reduce single awake
        }
        if (world.chars[n].status < 8 && !group_active(n)) {
            continue;
        }

        awake++;

        if (world.chars[n].used == USE_ACTIVE) {
            if ((n & 1023) == (world.globals->ticker & 1023) && !check_valid(n)) {
                continue;
            }
            world.chars[n].current_online_time++;
            world.chars[n].total_online_time++;
            if (world.chars[n].flags & (CF_PLAYER | CF_USURP)) {
                world.globals->total_online_time++;
                world.globals->online_per_hour[hour]++;
                if ((world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_SAYCOUNT] > 0) {
                    world.chars[n].data[CHD_SAYCOUNT]--;
                }
                if ((world.chars[n].flags & CF_PLAYER) && world.chars[n].data[CHD_BADWORDS] > 0) {
                    world.chars[n].data[CHD_BADWORDS]--;
                }
                if ((world.chars[n].flags & CF_PLAYER) && !(world.chars[n].flags & CF_INVISIBLE)) {
                    plon++;
                }
            }
            prof = game().profiler.start();
            Character(n).act();
            game().profiler.stop(12, prof);
        }
        Character(n).regenerate();
    }
    world.globals->character_cnt = cnt;
    world.globals->awake = awake;
    world.globals->body = body;
    world.globals->players_online = plon;
}

/* the world: respawns, effects, items, time of day and weather */
static void tick_world(void)
{
    unsigned long long prof;

    prof = game().profiler.start();
    pop_tick();
    game().profiler.stop(13, prof);
    prof = game().profiler.start();
    effect_tick();
    game().profiler.stop(14, prof);
    prof = game().profiler.start();
    item_tick();
    game().profiler.stop(15, prof);

    // do global updates like time of day, weather etc.
    prof = game().profiler.start();
    global_tick();
    game().profiler.stop(26, prof);
}

/* one game tick (Game::step() calls it 18 times a second) */
void tick(void)
{
    int hour;
    time_t t;
    struct tm *tm;

    game().profiler.tick();

    t = merc_time();
    tm = localtime(&t);
    hour = tm->tm_hour;

    tick_clock(hour);
    tick_send_ticks(hour);
    tick_read_commands();
    tick_logins();
    tick_send_changes();
    tick_characters(hour);
    tick_world();
    game().tick_counters.advance(); /* the client tick counter, the server load */
}

void player_exit(int nr)
{
    int cn;

    player[nr].state = LoginState::exit;
    player[nr].lasttick = world.globals->ticker;

    cn = player[nr].usnr;
    if (cn && cn > 0 && cn < MAXCHARS && world.chars[cn].player == nr) {
        world.chars[cn].player = 0;
    }
}
