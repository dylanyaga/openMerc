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
 * The quests (game().quests): what there is to do, and who is doing what.
 */
#ifndef OPENMERC_QUESTS_H
#define OPENMERC_QUESTS_H

#include "game/quests/quest_book.h"
#include "game/quests/quest_log.h"

struct Quests {
    QuestBook book;
    QuestLog log;
    int edition = 0; /* another one when content changes under those who play: every quest log is sent again */
};

#endif
