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
 * The players' quests (quest_log.h).
 */
#include "core/server.h"
#include "core/entity.h"
#include "game/quests/quest_book.h"
#include "game/quests/quest_log.h"

#include <algorithm>

namespace {

/* where the quest's state is or belongs in a player's list */
template <class List> auto place_of(List &list, int quest)
{
    return std::lower_bound(list.begin(), list.end(), quest,
                            [](const QuestState &s, int number) { return s.quest < number; });
}

} // namespace

const std::vector<QuestState> &QuestLog::of(Character player) const
{
    static const std::vector<QuestState> none;
    const auto at = players_.find(player.nr());

    return at == players_.end() ? none : at->second;
}

const QuestState *QuestLog::find(Character player, int quest) const
{
    const std::vector<QuestState> &list = of(player);
    const auto at = place_of(list, quest);

    return at != list.end() && at->quest == quest ? &*at : nullptr;
}

QuestState &QuestLog::entry(Character player, int quest)
{
    std::vector<QuestState> &list = players_[player.nr()];
    auto at = place_of(list, quest);

    if (at == list.end() || at->quest != quest) {
        at = list.insert(at, QuestState{.quest = quest});
    }
    return *at;
}

void QuestLog::forget(Character player, int quest)
{
    const auto at = players_.find(player.nr());

    if (at == players_.end()) {
        return;
    }
    std::erase_if(at->second, [quest](const QuestState &s) { return s.quest == quest; });
    if (at->second.empty()) {
        players_.erase(at);
    }
}

void QuestLog::forget_player(Character player)
{
    players_.erase(player.nr());
}

void QuestLog::forget_unknown(const QuestBook &book)
{
    for (auto &[player, list] : players_) {
        std::erase_if(list, [&book](const QuestState &s) { return !book.find(s.quest); });
    }
    std::erase_if(players_, [](const auto &p) { return p.second.empty(); });
}
