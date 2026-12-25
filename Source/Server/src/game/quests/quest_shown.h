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
 * What a client has been told of its player's quests (Connection::quests_shown; sent by sync_quests, quest_view.h).
 */
#ifndef OPENMERC_QUEST_SHOWN_H
#define OPENMERC_QUEST_SHOWN_H

#include <vector>

/* a quest under way */
struct QuestShown {
    int quest = 0;
    int edition = 0; /* Quests::edition when it was sent */
    bool ready = false;
    std::vector<int> have; /* by objective */

    bool operator==(const QuestShown &) const = default;
};

#endif
