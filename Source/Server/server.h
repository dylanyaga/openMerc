/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#ifndef _TIME_H
#include <time.h>
#endif

/* per-connection tick and output buffer sizes (server.c, sim.c) */
#define TBUFSIZE (4096*16)
#define OBUFSIZE (TBUFSIZE)

#include "gendefs.h"
#include "data.h"
#include "world.h"
#include "globals.h"
#include "client.h"
#include "protocol.h"
#include "connection.h"
#include "funcs.h"
#include "driver.h"
#include "macros.h"
#include "numbers.h"
#include "lab9.h"
