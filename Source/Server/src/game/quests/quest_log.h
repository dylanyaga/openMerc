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
 * What each player has to do with the quests (game().quests->log): those under way with their counts, and those done.
 * The world's state, not content: world.db's table player_quests (storage/db/quests_db.h).
 */
#ifndef OPENMERC_QUEST_LOG_H
#define OPENMERC_QUEST_LOG_H

#include <cstdint>
#include <map>
#include <vector>

class Character;
class QuestBook;

/* one player and one quest; a quest he never had to do with has none */
struct QuestState {
    int quest = 0;
    bool underway = false;
    std::vector<int> counts; /* by objective, while under way */
    int times_done = 0;
    int64_t last_done = 0; /* merc_time() */

    bool operator==(const QuestState &) const = default;
};

class QuestLog {
  public:
    /* by character number; each player's by quest number */
    using Players = std::map<int, std::vector<QuestState>>;

    /* the player's quests, by number */
    const std::vector<QuestState> &of(Character player) const;
    /* his state with a quest, or nullptr; and the same to change it, made when there is none */
    const QuestState *find(Character player, int quest) const;
    QuestState &entry(Character player, int quest);
    /* as if he had never heard of it */
    void forget(Character player, int quest);
    /* the character's number is a new player's */
    void forget_player(Character player);
    /* what players have of quests that are not in the book (any more) goes */
    void forget_unknown(const QuestBook &book);

    /* all of it, for storage */
    const Players &players() const
    {
        return players_;
    }
    void set_players(Players players)
    {
        players_ = std::move(players);
    }

  private:
    Players players_;
};

#endif
