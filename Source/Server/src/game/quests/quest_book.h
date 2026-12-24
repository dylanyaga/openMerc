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
 * All quests there are (game().quests->book): content, the TOML files in content/quests/ (storage/content.cpp), loaded
 * into world.db's table quests (storage/db/quests_db.h), from there into this at start-up. What a quest is:
 * Common/quest_data.h.
 */
#ifndef OPENMERC_QUEST_BOOK_H
#define OPENMERC_QUEST_BOOK_H

#include <map>
#include <vector>

#include "Common/quest_data.h"

class QuestBook {
  public:
    QuestBook() = default;
    explicit QuestBook(std::vector<Quest> quests);

    const std::vector<Quest> &all() const
    {
        return quests_;
    }
    /* the quest of this number, or nullptr */
    const Quest *find(int number) const;
    /* the quests a placed NPC (its template number) offers or takes back, by number; most NPCs have none */
    const std::vector<int> &of_npc(int npc) const;
    /* the quest a quest item is for, or nullptr */
    const Quest *collecting(int item_template) const;

    bool operator==(const QuestBook &o) const
    {
        return quests_ == o.quests_;
    }

  private:
    std::vector<Quest> quests_; /* by number */
    std::map<int, std::vector<int>> by_npc_;
    std::map<int, int> by_item_; /* quest items */
};

#endif
