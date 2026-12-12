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
 * The game's side of the network (game_net.cpp): GameNetEvents is what
 * the Game's Server (game().net) tells the game (net/net_events.h), and
 * xsend()/csend() are the old entry points to the game's connections.
 */
#ifndef OPENMERC_GAME_NET_H
#define OPENMERC_GAME_NET_H

#include "net/net_events.h"

class GameNetEvents : public NetEvents {
  public:
    /* the world's tick */
    unsigned int now(void) override;
    /* logs "New connection" */
    void connected(Connection &c) override;
    /* logs why, then logs the connection's player out */
    void dropping(Connection &c, const char *why) override;
    /* game().packet_stats */
    void queued(unsigned char type, int len) override;
    /* the player's comp_volume and raw_volume */
    void framed(Connection &c, int olen, int ilen) override;
    /* the world's send and recv counts */
    void sent(int bytes) override;
    void received(int bytes) override;
    /* game().profiler */
    unsigned long long timer_start(void) override;
    void timer_stop(int task, unsigned long long start) override;
};

/* queue a packet for / send bytes to the game's connection nr, if it is
   connected (the old entry points; callers move to the Connection
   methods as they are touched) */
void xsend(int nr, unsigned char *buf, int len);

struct _merc_Envelope;
/* one framed message into the tick's frame (for a player who logged in with the framed login) */
void xsend_message(int nr, const struct _merc_Envelope &message);
int csend(int nr, unsigned char *buf, int len);

#endif
