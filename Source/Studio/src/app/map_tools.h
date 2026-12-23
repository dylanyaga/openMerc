/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What the mouse does on the map: painting, dragging out areas and rectangles, selecting, grabbing and dropping items,
   NPCs and whole selections, placing new things. Every tool is told of the press, then of every frame (which holds or
   lets go), and then shows what it is about to do. No window needed: a Mouse says where the cursor is. */
#ifndef STUDIO_MAP_TOOLS_H
#define STUDIO_MAP_TOOLS_H

#include "edit/editor.h"
#include "view/map_view.h"

class Desk;

/* the mouse over the map, this frame */
struct Mouse {
    bool free = false;  /* no window is over the cursor */
    bool over = false;  /* it points at a tile (a drag that left the map points at the nearest one) */
    bool ready = false; /* the map can be worked on: its picture is made and nobody is dragging it along */
    bool pressed = false, down = false; /* the left button */
    bool shift = false, ctrl = false, alt = false;
    int x = -1, y = -1;   /* the tile pointed at: an object's own tile when its sprite is under the cursor */
    int cx = -1, cy = -1; /* the tile really under the cursor */
    float screen_x = 0, screen_y = 0;
    Found found = Found::None; /* what it points at */

    bool acts() const
    {
        return over && ready;
    }
    SelectMode mode() const
    {
        return shift ? SelectMode::Add : ctrl ? SelectMode::Remove : SelectMode::Replace;
    }
};

/* A drag from a tile: what is dragged moves by how far the cursor has moved, not to the tile under the cursor, so
   grabbing a tall sprite by its head does not move it. */
struct Grab {
    bool on = false;
    int x = 0, y = 0; /* the tile the cursor was on */

    void start(int from_x, int from_y)
    {
        *this = {true, from_x, from_y};
    }
    int dx(const Mouse &m) const
    {
        return on && m.over ? m.cx - x : 0;
    }
    int dy(const Mouse &m) const
    {
        return on && m.over ? m.cy - y : 0;
    }
};

/* the pencil, the filled rectangle, the flood fill and the eyedropper */
struct PaintTool {
    Grab rect; /* the rectangle being dragged out */

    void press(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    void show(Desk &d, const Mouse &m) const;
    bool cancel(Desk &d);
};

/* the named areas: a new one dragged out, a click that chooses one, its edges moved by their handles */
struct AreaTool {
    Grab fresh;  /* the new area's first corner */
    Grab handle; /* the chosen area's handle being dragged */

    void press_new(const Mouse &m);
    void press_choose(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    void show(Desk &d, const Mouse &m) const;
    bool cancel(Desk &d);
};

/* one item or NPC: a click selects it, holding on drags it; an armed template is placed */
struct ThingTool {
    Grab grab;
    int item = -1, npc = -1; /* the one being dragged */

    void press(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    void show(Desk &d, const Mouse &m) const;
    bool cancel(Desk &d);

  private:
    /* where the dragged one would land */
    void target(const Desk &d, const Mouse &m, int &x, int &y) const;
};

/* the selection: a click takes what it lands on, the wand what is connected; in Move the selection is dragged, on the
   Terrain Builder's Decoration tab the chosen decorations are, by pixels: they stay their tiles' */
struct SelectTool {
    Grab grab;
    Selection moving; /* what moves with it */
    struct Nudge {
        bool on = false;
        float x = 0, y = 0; /* where on the screen it was grabbed */
    } nudge;

    void press(Desk &d, const Mouse &m);
    void press_wand(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    void show(Desk &d, const Mouse &m) const;
    bool cancel(Desk &d);

  private:
    /* how far the decorations are dragged, in pixels of the picture */
    void dragged(const Desk &d, const Mouse &m, int &right, int &down) const;
};

/* the rectangle: dragged out it selects; in Move it is dragged, copied, cut and pasted */
struct RegionTool {
    bool has = false, pasting = false;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; /* the rectangle, its corners in any order */
    Grab making, moving;
    Clip clip;
    Selection base; /* the selection when the drag began: Shift and Ctrl work on it, not on each frame's */

    void press(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    void show(Desk &d, const Mouse &m) const;
    bool cancel(Desk &d);
    void copy(Desk &d);
    void cut(Desk &d);
    void erase(Desk &d);

  private:
    bool holds(int x, int y) const;
    void take(int ax, int ay, int bx, int by);
};

struct MapTools {
    PaintTool paint;
    AreaTool area;
    ThingTool thing;
    SelectTool select;
    RegionTool region;
    bool hold = false; /* Q is held: the paint tools and the wand select, to grab and move what is under them */

    /* the tool the mouse works with now */
    Tool tool(const Desk &d) const;
    /* a click selects an item or an NPC to edit it (in Move they only join the selection) */
    bool picks(const Desk &d) const;
    /* something is on the cursor: it shows where it would land instead of the tile it points at */
    bool dragging() const;
    /* a rectangle is being dragged out: the map scrolls along when the cursor leaves it */
    bool stretching() const;

    void press(Desk &d, const Mouse &m);
    void step(Desk &d, const Mouse &m);
    /* what is selected, and what the next click or the drop would do, as the view's markers and ghosts */
    void show(Desk &d, const Mouse &m) const;

    /* Escape: stops what is going on, the innermost thing first: a stroke, a rectangle, an item, NPC, area or selection
       on the cursor (it stays or goes back where it was), a template on the cursor, a paste, a pick, a portal's first
       end. Only when nothing was going on does it deselect. */
    void escape(Desk &d);
    /* stops every drag; true when there was one */
    bool cancel_drags(Desk &d);
    /* stops all of it and forgets the rectangle: another workspace is entered */
    void cancel_all(Desk &d);
};

/* the outline of a tile the next click takes: green, or red when it cannot */
void mark_tile(MapView &view, int x, int y, bool ok);

#endif
