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
#include <algorithm>
#include <iterator>
#include <numeric>

#include "net/packet_stats.h"
#include "app/game_log.h"

void PacketStats::log(void) const
{
    const int most = *std::max_element(std::begin(amounts_), std::end(amounts_));
    const int all = std::accumulate(std::begin(amounts_), std::end(amounts_), 0);

    for (int n = 0; n < (int)std::size(amounts_); n++) {
        if (amounts_[n] > most / 16) {
            xlog("%s type %2d: %5d (%.2f%%)", label_, n, amounts_[n], 100.0 / all * amounts_[n]);
        }
    }
}
