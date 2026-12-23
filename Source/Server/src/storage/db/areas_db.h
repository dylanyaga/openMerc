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
 * The map's named areas (game/world/area.h) in world.db (schema version 15): table areas, one row per area, as an
 * EncodedTable.
 */
#ifndef OPENMERC_AREAS_DB_H
#define OPENMERC_AREAS_DB_H

#include "storage/db/encoded_table.h"

class Areas;

EncodedTable areas_table(Areas &areas);

#endif
