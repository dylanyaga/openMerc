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
 * The game's side of the network (game_net.h).
 */
#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/game_net.h"
#include "app/game_log.h"
#include "Common/envelope.h"

unsigned int GameNetEvents::now(void)
{
    return globals()->ticker;
}

void GameNetEvents::connected(Connection &c)
{
    plog(c.nr(), "New connection");
}

void GameNetEvents::dropping(Connection &c, const char *why)
{
    plog(c.nr(), "%s", why);
    game().login.log_out(Character(c.usnr), c.nr(), 0);
}

void GameNetEvents::queued(unsigned char type, int len)
{
    game().packet_stats.count(type, len);
}

void GameNetEvents::framed(Connection &c, int olen, int ilen)
{
    Character(c.usnr)->comp_volume += olen;
    Character(c.usnr)->raw_volume += ilen;
}

void GameNetEvents::sent(int bytes)
{
    globals()->send += bytes;
}

void GameNetEvents::received(int bytes)
{
    globals()->recv += bytes;
}

unsigned long long GameNetEvents::timer_start(void)
{
    return game().profiler.start();
}

void GameNetEvents::timer_stop(int task, unsigned long long start)
{
    game().profiler.stop(task, start);
}

void xsend(int nr, unsigned char *buf, int len)
{
    if (nr < 1 || nr >= MAXPLAYER || !game().net.connection(nr).connected()) {
        return;
    }
    game().net.connection(nr).queue(buf, len);
}

void xsend_message(int nr, const merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(message, SV_PROTO, buf, sizeof(buf));

    if (!n) {
        plog(nr, "A message does not fit the frame");
        return;
    }
    xsend(nr, buf, (int)n);
}

int csend(int nr, unsigned char *buf, int len)
{
    if (nr < 1 || nr >= MAXPLAYER || !game().net.connection(nr).connected()) {
        return -1;
    }
    return game().net.connection(nr).send_raw(buf, len);
}

Connection *Player::session() const
{
    int nr = rec().connection;
    return nr > 0 && nr < MAXPLAYER ? &game().net.connection(nr) : nullptr;
}
