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
 * The quests there are (quest_book.h).
 */
#include "game/quests/quest_book.h"

#include <algorithm>

QuestBook::QuestBook(std::vector<Quest> quests) : quests_(std::move(quests))
{
    std::sort(quests_.begin(), quests_.end(), [](const Quest &a, const Quest &b) { return a.number < b.number; });
    for (const Quest &q : quests_) {
        by_npc_[q.giver].push_back(q.number);
        if (q.ender != q.giver) {
            by_npc_[q.ender].push_back(q.number);
        }
        for (const QuestObjective &o : q.objectives) {
            if (o.goal == QuestGoal::collect) {
                by_item_[o.item] = q.number;
            }
        }
    }
}

const Quest *QuestBook::find(int number) const
{
    const auto at = std::lower_bound(quests_.begin(), quests_.end(), number,
                                     [](const Quest &q, int n) { return q.number < n; });

    return at != quests_.end() && at->number == number ? &*at : nullptr;
}

const std::vector<int> &QuestBook::of_npc(int npc) const
{
    static const std::vector<int> none;
    const auto at = by_npc_.find(npc);

    return at == by_npc_.end() ? none : at->second;
}

const Quest *QuestBook::collecting(int item_template) const
{
    const auto at = by_item_.find(item_template);

    return at == by_item_.end() ? nullptr : find(at->second);
}
