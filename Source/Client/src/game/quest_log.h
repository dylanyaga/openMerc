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
 * The quests the player has taken, as the server tells them (client().quest_log), and the window that lists them:
 * each with what is done of it. A click on one opens its page (game/quest_page.h). Drawn by quest_log_view.cpp.
 */
#ifndef OPENMERC_CLIENT_QUEST_LOG_H
#define OPENMERC_CLIENT_QUEST_LOG_H

#include <string>
#include <vector>

#include "Common/proto/gen/merc.pb.h"
#include "gfx/render.h"
#include "game/panel.h"

inline constexpr int QUEST_ROW_H = 12; /* a line of the window */

struct QuestLogLine {
    std::string text;
    unsigned have, need;
    int sprite = 0; /* of the item it is about */
};
struct QuestLogEntry {
    unsigned quest;
    std::string title;
    int rank; /* it is meant for */
    bool ready;
    std::vector<QuestLogLine> lines;
};
std::vector<QuestLogLine> quest_lines(const merc_QuestLine *lines, unsigned count);

class QuestLog {
  public:
    /* one line of the window */
    struct Row {
        std::string text;
        color_t colour;
        unsigned quest; /* a click opens it */
        bool title;
    };
    unsigned hover = 0; /* the quest under the mouse, 0 = none */

    void received(const merc_QuestLogEntry &message);
    /* the server tells all of it again */
    void clear()
    {
        *this = {};
    }
    const std::vector<QuestLogEntry> &all() const
    {
        return entries_;
    }
    const QuestLogEntry *find(unsigned quest) const;

    /* what the window shows from its first line on */
    std::vector<Row> rows() const;
    int first_row() const
    {
        return first_;
    }
    void scroll(int rows);
    int mouse(int x, int y, int state); /* 1 = the click was the window's */

  private:
    std::vector<QuestLogEntry> entries_; /* by rank, then by number */
    int first_ = 0;                      /* scrolled so many lines down */
};

/* a quest's colour by the rank it is meant for against the player's: red far above, orange, yellow, green, grey far
   below */
color_t quest_colour(int rank);

extern const Panel quest_log_panel;

#endif
