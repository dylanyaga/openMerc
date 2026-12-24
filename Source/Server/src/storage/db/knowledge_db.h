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
 * What the NPCs know in world.db (schema version 32): table knowledge, content: a row per file of content/knowledge/ with
 * its text, so that a new kind of file or answer needs no new column.
 */
#ifndef OPENMERC_KNOWLEDGE_DB_H
#define OPENMERC_KNOWLEDGE_DB_H

#include "storage/db/encoded_table.h"

struct Knowledge;

EncodedTable knowledge_table(Knowledge &knowledge);

#endif
