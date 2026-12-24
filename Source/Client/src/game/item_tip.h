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
 * The item tooltip: when the mouse rests on an item (backpack, worn, the open
 * shop, loot or depot window, the ground) the client asks the server what it
 * is (Describe) and shows the answer (ItemInfo) in a box by the mouse: name,
 * description, and a table of what it requires, gives and changes against what
 * is worn. item_tip.cpp is the waiting, asking and remembering and the layout
 * of the box (no drawing); item_tip_view.cpp draws it. client().item_tip.
 */
#ifndef OPENMERC_ITEM_TIP_H
#define OPENMERC_ITEM_TIP_H

#include <string>
#include <vector>

#include "Common/proto/gen/merc.pb.h"

/* what the mouse rests on; place is a merc_Describe_Place, -1 = nothing */
struct TipTarget {
    int place = -1;
    int slot = 0;
    int x = 0, y = 0; /* the ground tile */
    int cn = 0;       /* the shop, body or depot owner */
    bool depot = false;
    unsigned sprite = 0; /* the item's picture: another item in the same place is another target */

    bool valid() const
    {
        return place >= 0;
    }
    bool operator==(const TipTarget &) const = default;
};

/* what the server said about an item */
struct TipRow {
    std::string label;
    int required = 0, modifier = 0, active = 0;
    int diff[2] = {};
    bool unmet = false;
};
struct TipText {
    bool found = false;
    std::string name, description, condition;
    std::vector<std::string> compare_with; /* what each diff column is measured against, "" = nothing */
    std::vector<TipRow> rows;
};

/* one piece of text of the box, at a canvas position */
struct TipOp {
    int x, y, font;
    std::string text;
};
struct TipLayout {
    int x = 0, y = 0, w = 0, h = 0; /* the box on the canvas */
    std::vector<TipOp> ops;
};

class ItemTip {
  public:
    static constexpr unsigned send_after = 120; /* ms the mouse rests before the server is asked */
    static constexpr unsigned show_after = 350; /* ms before the box appears */
    static constexpr unsigned ask_again =
            1000; /* ms after a question that brought nothing: too far, too dark, or the server had too many */

    /* every frame: what the mouse is over now (an invalid target for nothing) and the time in ms */
    void hover(const TipTarget &target, unsigned now);
    /* the server's answer; one to an old question is dropped */
    void received(const merc_ItemInfo &info);
    /* what was said may no longer hold (the items, the requirements or what is worn changed): it stays
       shown until the new answer comes */
    void forget(void);
    /* what to draw, or none while the mouse has not rested long enough or the answer has not come */
    const TipText *shown(unsigned now) const;

  private:
    struct Entry {
        TipTarget target;
        TipText text;
        bool stale = false; /* said before something changed: still shown, asked again */
        unsigned asked = 0;
    };
    const Entry *find(const TipTarget &target) const;

    TipTarget current_;  /* what the mouse is over */
    unsigned since_ = 0; /* when it came over it */
    TipTarget pending_target_;
    bool pending_ = false; /* a question is out */
    unsigned asked_ = 0;   /* when it was asked */
    unsigned request_ = 0; /* its number */
    std::vector<Entry> cache_;
};

/* what the mouse is over, from the highlight the mouse code set this frame */
TipTarget tip_target(void);
/* the box and its text for a mouse at (mx, my) on a canvas of cw x ch */
TipLayout tip_layout(const TipText &text, int mx, int my, int cw, int ch);
/* draws the box when the mouse has rested on an item (after everything else, so it is on top) */
void draw_item_tip(void);

#endif
