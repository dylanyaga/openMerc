/*
 * The pentagram quest's round: how many pentagrams must be active at once
 * for the next activation to solve the quest (use_pentagram,
 * item_pentagram.cpp). 54 at start-up; each solve rolls a new number from
 * the players online. Not saved: a restart starts at 54 again.
 *
 * One PentagramQuest belongs to the Game (game().pentagrams).
 */
#ifndef OPENMERC_PENTAGRAM_QUEST_H
#define OPENMERC_PENTAGRAM_QUEST_H

class PentagramQuest {
  public:
    int needed(void) const
    {
        return needed_;
    }
    /* the quest was solved: the players online plus three rolls of 0..19 */
    void new_round(int players_online);

  private:
    int needed_ = 54;
};

#endif
