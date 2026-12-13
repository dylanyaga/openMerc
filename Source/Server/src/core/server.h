/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#ifndef _TIME_H
#include <time.h>
#endif

/* per-connection tick and output buffer sizes (server.c, sim.c) */
/* one tick's messages to a client, before compression: the first update of the whole 70x70 grid is the biggest */
#define TBUFSIZE MAX_TICK_BYTES
/* what goes out (compressed) */
#define OBUFSIZE (4096 * 16)

#include "core/gendefs.h"
#include "core/data.h"
#include "core/world.h"
#include "net/client.h"
#include "Common/packet.h"
#include "core/macros.h"
#include "core/numbers.h"
#include "app/game.h" /* game(), game_world(), globals(): what the handles reach */
