/*
 * The bytes the server sends, counted by packet type as Connection::queue
 * (connection.cpp) puts each packet into a player's tick; the short map
 * updates (types over 128) and the light updates (SV_SETMAP3..6) are also
 * counted together. The god command #pktcnt logs the common types (log()).
 *
 * One PacketStats belongs to the Game (game().packet_stats).
 */
#ifndef OPENMERC_PACKET_STATS_H
#define OPENMERC_PACKET_STATS_H

class PacketStats {
  public:
    /* a packet of `len` bytes whose first byte is `type` */
    void count(unsigned char type, int len);
    /* log each type sent more than a sixteenth as much as the most common
       one: bytes and share of all; then the short map updates (as type 256)
       and the light updates (257) */
    void log(void) const;

  private:
    int bytes[256] = {};
    int mapshort = 0;
    int light = 0;
};

#endif
