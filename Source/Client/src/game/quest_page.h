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
 * The quest window over the world (client().quest_page): what an NPC has for the player as a list, or one quest to
 * read, with what is to be done, what it gives, and the buttons to take it, hand it in or give it up. The server opens
 * it and closes it; the player closes it too, and it takes only the clicks on itself. Drawn by quest_page_view.cpp.
 */
#ifndef OPENMERC_QUEST_PAGE_H
#define OPENMERC_QUEST_PAGE_H

#include <string>
#include <vector>

#include "Common/proto/gen/merc.pb.h"
#include "gfx/render.h"
#include "game/layout.h"
#include "game/panel.h"
#include "game/quest_log.h"

class QuestPage {
  public:
    /* one thing on the page, from the page's top */
    struct Row {
        std::string text;
        color_t colour = COL_FONT;
        int scale = 1;
        int y = 0, h = 0;
        int icon = 0;                                    /* the picture before the text */
        int choice = -1;                                 /* a reward to choose: its number */
        unsigned quest = 0;                              /* a quest of the list: a click opens it */
        merc_QuestMark mark = merc_QuestMark_QUEST_NONE; /* before the text */
    };
    struct Button {
        const char *label;
        merc_QuestAct_Action action;
        bool closes; /* it only closes the window */
        ui_rect at;
    };
    static constexpr int W = 380, HEAD = 26, FOOT = 34; /* the title bar and the buttons below the page */

    void received(const merc_QuestList &list);
    void received(const merc_QuestPage &page);
    void received(const merc_QuestGifts &gifts);
    void received(const merc_QuestText &text); /* the last piece opens the window */
    /* the log changed: the counts of a page being read, or it is gone */
    void log_changed(unsigned quest);

    bool open() const
    {
        return shown_.what != What::nothing;
    }
    void close();
    /* the window's place, for the canvas as it is now */
    void place();

    const std::string &npc() const
    {
        return shown_.npc;
    }
    const std::vector<Row> &rows() const
    {
        return rows_;
    }
    std::vector<Button> buttons() const;
    /* the part of the canvas the rows are drawn in, and how far they are scrolled up */
    ui_rect body() const;
    int scrolled() const
    {
        return scroll_;
    }
    int height() const; /* of all rows */
    int chosen() const
    {
        return chosen_;
    }
    ui_rect close_rect() const;

    void scroll(int lines);
    int mouse(int x, int y, int state); /* 1 = the click was the window's */

  private:
    enum class What {
        nothing,
        ask, /* a merchant with quests: the shop, or the quests of the list */
        list,
        page
    };
    struct Gift {
        int kind;
        unsigned amount;
        std::string name;
        int sprite;
        bool choice;
    };
    struct Contents {
        What what = What::nothing;
        unsigned quest = 0, cn = 0;
        std::string npc, title, text;
        int rank = 0;
        merc_QuestMark mark = merc_QuestMark_QUEST_NONE;
        std::vector<QuestLogLine> lines;
        std::vector<Gift> gifts;
        std::vector<Row> list;
    };

    Contents shown_, coming_; /* a page is put together before it is shown */
    std::vector<Row> rows_;
    int scroll_ = 0;
    int chosen_ = -1;
    bool sure_ = false; /* "Give up" was pressed once */

    void show(Contents c);
    void build();
    void press(const Button &b);
};

extern const Panel quest_page_panel;

#endif
