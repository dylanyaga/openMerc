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

/* The game's tick: Game::tick() and its phases (app/game.h), in order, and a
   few helpers of the characters' part. */

#include "app/game.h"
#include "core/server.h"
#include "app/game_log.h"

void Character::play_sound(int sound, int vol, int pan) const
{
    Character cn = *this;
    unsigned char buf[16] = {};
    int nr;

    nr = cn->player;

    if (!nr) {
        return;
    }

    buf[0] = SV_PLAYSOUND;
    put_s32(buf + 1, sound);
    put_s32(buf + 5, vol);
    put_s32(buf + 9, pan);

    xsend(nr, buf, 13);
}

void Character::stone_companion(int mode) const
{
    Character cn = *this;
    int co;

    if (!(cn->flags & CF_PLAYER)) {
        return;
    }
    if (!(co = cn->data[CHD_COMPANION])) {
        return;
    }
    if (!Character(co).active()) {
        return;
    }
    if (Character(co)->data[CHD_MASTER] != cn.nr()) {
        return;
    }
    if (mode) {
        Character(co)->flags |= CF_STONED;
    } else {
        Character(co)->flags &= ~CF_STONED;
    }
}

/* a playing (or leaving) connection's tick: its counter, and stone for lag */
static void connection_tick(Connection &c)
{
    int cn;

    c.ltick++;

    if (c.state == LoginState::normal) {
        cn = c.usnr;

        if (cn && Character(cn)->data[CHD_LAG] && (Character(cn)->flags & CF_PLAYER)) {
            if (c.ltick > c.rtick + Character(cn)->data[CHD_LAG] && !(Character(cn)->flags & CF_STONED)) {
                chlog(cn, "Turned to stone due to lag (%.2fs)", (c.ltick - c.rtick) / 18.0);
                Character(cn)->flags |= CF_STONED;
                Character(cn).stone_companion(1);
            } else if (c.ltick < c.rtick + Character(cn)->data[CHD_LAG] - TICKS && (Character(cn)->flags & CF_STONED)) {
                chlog(cn, "Unstoned, lag is gone");
                Character(cn)->flags &= ~CF_STONED;
                Character(cn).stone_companion(0);
            }
        }
    }
}

int Character::check_sanity() const
{
    Character cn = *this;
    int n, in;

    if (cn->x < 1 || cn->y < 1 || cn->x > MAPX - 2 || cn->y > MAPY - 2) {
        chlog(cn.nr(), "Killed character %s (%d) for invalid data", cn->name, cn.nr());
        cn.die(Character());
        return 0;
    }

    n = cn->x + cn->y * MAPX;
    if (Tile(n)->ch != (unsigned int)cn.nr()) {
        chlog(cn.nr(), "Not on map (%d)!", Tile(n)->ch);
        if (Tile(n)->ch) {
            chlog(cn.nr(), "drop=%d", cn.place_near(900, 900, 900, 900));
        } else {
            Tile(n)->ch = cn.nr();
        }
    }

    if (cn.is_building()) {
        return 1;
    }

    for (n = 0; n < 40; n++) {
        if ((in = cn->item[n]) != 0) {
            if (Item(in)->carried != cn.nr() || Item(in)->used != USE_ACTIVE) {
                xlog("Reset item %d (%s,%d) from char %d (%s)", in, Item(in)->name, Item(in)->used, cn.nr(), cn->name);
                cn->item[n] = 0;
            }
        }
    }

    for (n = 0; n < 62; n++) {
        if ((in = cn->depot[n]) != 0) {
            if (Item(in)->carried != cn.nr() || Item(in)->used != USE_ACTIVE) {
                xlog("Reset depot item %d (%s,%d) from char %d (%s)", in, Item(in)->name, Item(in)->used, cn.nr(),
                     cn->name);
                cn->depot[n] = 0;
            }
        }
    }

    for (n = 0; n < 20; n++) {
        if ((in = cn->worn[n]) != 0) {
            if (Item(in)->carried != cn.nr() || Item(in)->used != USE_ACTIVE) {
                xlog("Reset worn item %d (%s,%d) from char %d (%s)", in, Item(in)->name, Item(in)->used, cn.nr(),
                     cn->name);
                cn->worn[n] = 0;
            }
        }
        if ((in = cn->spell[n]) != 0) {
            if (Item(in)->carried != cn.nr() || Item(in)->used != USE_ACTIVE) {
                xlog("Reset spell item %d (%s,%d,%d) from char %d (%s)", in, Item(in)->name, Item(in)->carried,
                     Item(in)->used, cn.nr(), cn->name);
                cn->spell[n] = 0;
            }
        }
    }

    if ((cn->flags & CF_STONED) && !(cn->flags & CF_PLAYER)) {
        int co;

        if (!(co = cn->data[CHD_MASTER]) || !Character(co).active()) {
            cn->flags &= ~CF_STONED;
            chlog(cn.nr(), "oops, stoned removed");
        }
    }

    return 1;
}

void Character::check_expiry() const
{
    Character cn = *this;
    int erase = 0, t, week = 60 * 60 * 24 * 7, day = 60 * 60 * 24;

    t = merc_time();

    if (cn->points_tot == 0) {
        if (cn->login_date + 3 * day < t) {
            erase = 1;
        }
    } else if (cn->points_tot < 10000) {
        if (cn->login_date + 1 * week < t) {
            erase = 1;
        }
    } else if (cn->points_tot < 100000) {
        if (cn->login_date + 2 * week < t) {
            erase = 1;
        }
    } else if (cn->points_tot < 1000000) {
        if (cn->login_date + 4 * week < t) {
            erase = 1;
        }
    } else {
        if (cn->login_date + 6 * week < t) {
            erase = 1;
        }
    }
    if (erase) {
        xlog("Should have erased player %s, %d exp; however disabled during development", cn->name, cn->points_tot);
        //god_destroy_items(cn);
        //cn->used=USE_EMPTY;
    }
}

int Character::group_active() const
{
    Character cn = *this;
    if ((cn->flags & (CF_PLAYER | CF_USURP | CF_NOSLEEP)) && cn->used == USE_ACTIVE) {
        return 1;
    }

    if (cn->data[CHD_AWAKE]) {
        return 1;
    }

    return 0;
}

/* ---- the tick, in phases (called in this order by tick()) ---- */

/* the game clock: ticker, uptime statistics, a player saved now and then */
void Game::tick_clock(int hour)
{
    world.globals->ticker++;
    world.globals->uptime++;

    world.globals->uptime_per_hour[hour]++;
}

/* send each playing (or leaving) client its tick, count who is online */
void Game::tick_send_ticks(int hour)
{
    int n, online = 0;

    // send tick to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (game().net.connection(n).state != LoginState::normal &&
            game().net.connection(n).state != LoginState::exit) {
            continue;
        }
        connection_tick(game().net.connection(n));
        if (game().net.connection(n).state == LoginState::normal) {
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
void Game::tick_read_commands(void)
{
    int n;

    // check for player commands and translate to character commands, also does timeout checking
    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        while (game().net.connection(n).in_len >= 16) {
            game().client_commands.run(game().net.connection(n));
            game().net.connection(n).in_len -= 16;
            memmove(game().net.connection(n).inbuf, game().net.connection(n).inbuf + 16, 240);
        }
        game().login.check_idle(game().net.connection(n));
    }
}

/* advance connections that are still logging in */
void Game::tick_logins(void)
{
    int n;

    // do login stuff
    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (game().net.connection(n).state == LoginState::normal) {
            continue;
        }
        game().login.step(game().net.connection(n));
    }
}

/* send each playing client what changed: map and character */
void Game::tick_send_changes(void)
{
    int n;
    unsigned long long prof;

    // send changes to players
    for (n = 1; n < MAXPLAYER; n++) {
        if (!game().net.connection(n).sock) {
            continue;
        }
        if (game().net.connection(n).state != LoginState::normal) {
            continue;
        }
//#define SPEEDTEST
#ifdef SPEEDTEST
        {
            int zz;

            for (zz = 0; zz < 80; zz++) {
                prof = game().profiler.start();
                game().view.update(game().net.connection(n));
                game().profiler.stop(10, prof);
                prof = game().profiler.start();
                game().view.send_changes(game().net.connection(n));
                game().profiler.stop(11, prof);
            }
        }
#else
        prof = game().profiler.start();
        game().view.update(game().net.connection(n));
        game().profiler.stop(10, prof);
        prof = game().profiler.start();
        game().view.send_changes(game().net.connection(n));
        game().profiler.stop(11, prof);
#endif
    }
}

/* let the characters act (players' commands, NPC drivers), regenerate,
   expire, remove old bodies; character statistics */
void Game::tick_characters(int hour)
{
    int n, cnt, awake, body, plon;
    unsigned long long prof;

    // let characters act
    cnt = awake = body = plon = 0;

    if ((world.globals->ticker & 63) == 0) {
        Character(game().tick_counters.next_to_wake())->data[CHD_AWAKE] = TICKS * 60;
    }

    for (n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_EMPTY) {
            continue;
        }
        cnt++;

        if (Character(n)->flags & CF_UPDATE) {
            Character(n).recompute();
            Character(n)->flags &= ~CF_UPDATE;
        }

        if (Character(n)->used == USE_NONACTIVE && (n & 1023) == (world.globals->ticker & 1023)) {
            Character(n).check_expiry();
        }
        if (Character(n)->flags & CF_BODY) {
            if (!(Character(n)->flags & CF_PLAYER) && Character(n)->data[CHD_BODY_AGE]++ > TICKS * 60 * 30) {
                chlog(n, "removing lost body");
                Character(n).destroy_items();
                Character(n)->used = USE_EMPTY;
                continue;
            }
            body++;
            continue;
        }

        if (Character(n)->data[CHD_AWAKE] > 0) {
            Character(n)->data[CHD_AWAKE]--; // reduce single awake
        }
        if (Character(n)->status < 8 && !Character(n).group_active()) {
            continue;
        }

        awake++;

        if (Character(n)->used == USE_ACTIVE) {
            if ((n & 1023) == (world.globals->ticker & 1023) && !Character(n).check_sanity()) {
                continue;
            }
            Character(n)->current_online_time++;
            Character(n)->total_online_time++;
            if (Character(n)->flags & (CF_PLAYER | CF_USURP)) {
                world.globals->total_online_time++;
                world.globals->online_per_hour[hour]++;
                if ((Character(n)->flags & CF_PLAYER) && Character(n)->data[CHD_SAYCOUNT] > 0) {
                    Character(n)->data[CHD_SAYCOUNT]--;
                }
                if ((Character(n)->flags & CF_PLAYER) && Character(n)->data[CHD_BADWORDS] > 0) {
                    Character(n)->data[CHD_BADWORDS]--;
                }
                if ((Character(n)->flags & CF_PLAYER) && !(Character(n)->flags & CF_INVISIBLE)) {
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
void Game::tick_world(void)
{
    unsigned long long prof;

    prof = game().profiler.start();
    game().populator.tick();
    game().profiler.stop(13, prof);
    prof = game().profiler.start();
    game().effect_ticker.tick();
    game().profiler.stop(14, prof);
    prof = game().profiler.start();
    game().item_ticker.tick();
    game().profiler.stop(15, prof);

    // do global updates like time of day, weather etc.
    prof = game().profiler.start();
    game().global_tick.tick();
    game().profiler.stop(26, prof);
}

/* one game tick (Game::step() calls it 18 times a second) */
void Game::tick(void)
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
