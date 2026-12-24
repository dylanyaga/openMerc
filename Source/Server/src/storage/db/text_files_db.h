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
 * Content that is kept in world.db as the text of its files (schema versions 32 and 35): a table with a row per file, its
 * name and its text, so that a new kind of file or value needs no new column. What the NPCs know, and the small tables
 * of the game (content/knowledge/, content/tables/).
 */
#ifndef OPENMERC_TEXT_FILES_DB_H
#define OPENMERC_TEXT_FILES_DB_H

#include "storage/db/encoded_table.h"

struct GameTables;
struct Knowledge;

EncodedTable knowledge_table(Knowledge &knowledge);
EncodedTable game_tables_table(GameTables &tables);

#endif
