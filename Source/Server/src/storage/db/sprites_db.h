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
 * The sprites' numbers and names (game/world/sprite_table.h) in world.db (schema version 37): table sprites, a row for
 * each, as an EncodedTable.
 */
#ifndef OPENMERC_SPRITES_DB_H
#define OPENMERC_SPRITES_DB_H

#include "storage/db/encoded_table.h"

class SpriteTable;

EncodedTable sprites_table(SpriteTable &sprites);

#endif
