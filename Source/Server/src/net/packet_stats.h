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
 * How much of each kind of message there was, by the kind's number (its tag
 * in the Envelope). The Game has two: the bytes sent to players
 * (game().packet_stats, counted by Connection::queue; #pktcnt logs them) and
 * the messages their clients sent (game().command_stats, counted by the
 * command parser; #pktcl).
 */
#ifndef OPENMERC_PACKET_STATS_H
#define OPENMERC_PACKET_STATS_H

class PacketStats {
  public:
    /* label: what a line of the log begins with */
    explicit PacketStats(const char *label) : label_(label)
    {}
    void count(unsigned char type, int amount = 1)
    {
        amounts_[type] += amount;
    }
    /* log each type with more than a sixteenth of what the most common one
       has: the amount and its share of all */
    void log(void) const;

  private:
    const char *label_;
    int amounts_[256] = {};
};

#endif
