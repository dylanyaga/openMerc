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
 * The migration that splits a character's data[] and text_slots into the columns of the fields they hold
 * (core/char_layout.h): done in code, because what a slot means depends on the kind of character.
 */
#ifndef OPENMERC_STORAGE_DB_SLOT_SPLIT_H
#define OPENMERC_STORAGE_DB_SLOT_SPLIT_H

#include <string>

#include "storage/db/db.h"

/* adds the columns to `table` (characters or char_templates), fills them from data and text_slots, drops the two */
bool split_character_slots(Db &db, const char *table);

/* drops what the NPCs taught for an item, and the two teachers' special greeting: quests do that now. A world that comes
   from before the split never had these columns */
bool drop_teaching_columns(Db &db);
/* step 31: the fields nobody read: a player's "fighting in the arena", what the shops bought and sold of an item */
bool drop_unread_columns(Db &db);

/* step 34: how long an NPC stays away after its death (a world split by a newer server has the column) */
bool add_respawn_columns(Db &db);

#endif
