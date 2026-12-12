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
 * The bytes sent per packet type (packet_stats.h).
 */
#include "core/server.h"
#include "net/packet_stats.h"
#include "app/game_log.h"

void PacketStats::count(unsigned char type, int len)
{
    int pnr = type;

    bytes[pnr] += len;
    if (pnr > 128) {
        mapshort += len;
    } else if (pnr == SV_SETMAP3 || pnr == SV_SETMAP4 || pnr == SV_SETMAP5 || pnr == SV_SETMAP6) {
        light += len;
    }
}

void PacketStats::log(void) const
{
    int n, m = 0, tot = 0;

    for (n = 0; n < 256; n++) {
        tot += bytes[n];
        if (bytes[n] > m) {
            m = bytes[n];
        }
    }

    for (n = 0; n < 256; n++) {
        if (bytes[n] > m / 16) {
            xlog("pkt type %2d: %5d (%.2f%%)", n, bytes[n], 100.0 / tot * bytes[n]);
        }
    }
    xlog("pkt type %2d: %5d (%.2f%%)", n, mapshort, 100.0 / tot * mapshort);
    n++;
    xlog("pkt type %2d: %5d (%.2f%%)", n, light, 100.0 / tot * light);
}
