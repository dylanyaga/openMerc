/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#ifndef _TIME_H
#include <time.h>
#endif

/* per-connection tick and output buffer sizes (server.c, sim.c) */
#define TBUFSIZE (4096 * 16)
#define OBUFSIZE (TBUFSIZE)

#include "core/gendefs.h"
#include "core/data.h"
#include "core/world.h"
#include "net/client.h"
#include "net/protocol.h"
#include "net/connection.h"
#include "game/npc/driver.h"
#include "core/macros.h"
#include "core/numbers.h"
#include "game/npc/lab9.h"
#include "app/game.h" /* game(), game_world(), globals(): what the handles reach */
