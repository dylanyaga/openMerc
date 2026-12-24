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
 * What a player may do with a quest: how it stands for him, taking it, completing it, giving it up, and what counts for
 * it. The quests are in game().quests->book, what he did in game().quests->log.
 */
#ifndef OPENMERC_QUEST_RULES_H
#define OPENMERC_QUEST_RULES_H

#include "core/entity/character.h"
#include "Common/quest_data.h"
#include "Common/proto/gen/merc.pb.h"

#include <vector>

struct GoalRules;
struct QuestState;

inline constexpr int QUESTS_AT_ONCE = 25;   /* a player's log holds no more */
inline constexpr int QUEST_TALK_RANGE = 10; /* tiles: how near an NPC must be to talk about quests */
inline constexpr int QUEST_FAR_BELOW =
        5; /* ranks: a quest so far below the player gets no mark (it is still offered) */

/* one player and one quest: nothing is kept here, it is worked out from the book, the log and the player */
class PlayerQuest {
  public:
    PlayerQuest(Character player, const Quest &quest);

    bool underway() const;
    /* settled on the spot; at its NPC it is READY with all it asks for at hand, UNDERWAY without */
    bool is_trade() const;
    /* he may take it: his rank, the quests before it, how often it can be done */
    bool offered() const;
    /* it is under way and everything is done */
    bool ready() const;
    int have(size_t objective) const;

    /* what this NPC (its template number) has with it for him */
    merc_QuestMark at(int npc) const;

    /* why he can't, or nullptr: then it is done */
    const char *accept() const;
    const char *complete(unsigned choice) const;
    const char *abandon() const;
    /* someone died and he gets the kill */
    void count_death(Character victim) const;
    /* he talks with an NPC */
    void count_talk(Character npc) const;
    /* he is where he stands */
    void count_place() const;
    /* he uses a placed item, true: it counts */
    bool count_use(Item thing) const;
    /* tells him how far he is with an objective, and when that was the last */
    void tell_progress(size_t objective) const;

  private:
    Character player_;
    const Quest &quest_;
    const QuestState *state_; /* nullptr = he never had to do with it */

    bool may_repeat() const;
    void progress(size_t objective) const;
    void count(bool (*GoalRules::*counts)(const QuestObjective &, Character), Character who) const;
};

/* the mark over an NPC's head for this player */
merc_QuestMark quest_mark(Character player, Character npc);
/* he is near enough to talk to it and sees it */
bool quest_near(Character player, Character npc);
/* whose quests a kill counts for: the player's (a follower's kill is its master's) and those of his group he sees */
std::vector<Character> quest_sharers(Character killer);
/* killer killed victim: it counts for their quests */
void quest_death(Character killer, Character victim);

/* the player looks at an NPC near him: it may be who a quest sends him to */
void quest_talk(Character player, Character npc);
/* once a tick: he may have found what a quest sends him to */
void quest_place(Character player);
/* he uses a placed item; true: it was for a quest */
bool quest_use(Character player, Item thing);

#endif
