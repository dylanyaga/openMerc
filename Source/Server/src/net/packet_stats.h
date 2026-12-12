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
 * The bytes the server sends, counted by message type (its Envelope tag) as
 * Connection::queue (connection.cpp) puts each message into a player's tick.
 * The god command #pktcnt logs the common types (log()).
 *
 * One PacketStats belongs to the Game (game().packet_stats).
 */
#ifndef OPENMERC_PACKET_STATS_H
#define OPENMERC_PACKET_STATS_H

class PacketStats {
  public:
    /* a message of `len` bytes of the given type */
    void count(unsigned char type, int len);
    /* log each type sent more than a sixteenth as much as the most common
       one: bytes and share of all */
    void log(void) const;

  private:
    int bytes[256] = {};
};

#endif
