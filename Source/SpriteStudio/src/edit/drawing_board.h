/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a figure wears: put on, taken off, and what is seen of it. */
/* An emblem while it is being drawn: a square of small squares, its colours, and the way back. */
#ifndef FIGURES_DRAWING_BOARD_H
#define FIGURES_DRAWING_BOARD_H

#include <string>
#include <vector>

#include "figure/figure.h"

class DrawingBoard {
  public:
    static constexpr int LEAST = 8, USUAL = 16, MOST_COLOURS = 9;
    static constexpr char EMPTY = '.';

    /* for this place: with the emblem he has there, or empty */
    void begin(const Figure &figure, Place at, bool with_his);
    /* instead of what is drawn: a step that can be undone */
    void begin_empty();
    void begin_with(const Figure &look);

    /* squares to a side */
    int side() const
    {
        return (int)now().rows.size();
    }
    char at(int x, int y) const
    {
        return now().rows[(size_t)y][(size_t)x];
    }
    bool empty() const;
    /* The first is '1' on the board. */
    const std::vector<Material> &colours() const
    {
        return now().colours;
    }

    /* A line of squares gets this colour (or EMPTY), as the mouse goes from one place to the next. All until settle() is
       one step. Places beside the board are fine. */
    void line(int x0, int y0, int x1, int y1, char colour);
    /* the square and all that is joined to it and like it */
    void fill(int x, int y, char colour);
    /* More or fewer squares, around the middle; each stays as large as it was. One step until something else is done, so
       what a smaller board cuts off comes back with a larger one. */
    void resize(int side);
    /* one more, like the last; its place in the list */
    size_t add_colour();
    void set_colour(size_t which, const Material &value);
    void settle();

    bool can_undo() const
    {
        return is > 0;
    }
    bool can_redo() const
    {
        return is + 1 < states.size();
    }
    void undo();
    void redo();

    /* what is drawn on one half is on the other too */
    bool mirrored = false;

    /* The emblem as a look to put on, called so, for the place it was begun at. For the wardrobe it is not moved from its
       usual spot; for him it is moved as the one was that he had there. */
    Figure look(const std::string &name, bool for_him) const;

    /* another number after every change */
    unsigned revision() const
    {
        return changes;
    }

  private:
    struct State {
        std::vector<std::string> rows;
        std::vector<Material> colours; /* at least one */
        double wide = 0;               /* pixels */
    };
    enum class Doing {
        Nothing,
        Line,
        Resize
    };

    const State &now() const
    {
        return states[is];
    }
    State &step();
    /* what the emblem is on the board; nullptr: nothing */
    State from(const Worn *emblem, const std::vector<Material> &materials) const;
    void set(State &on, int x, int y, char colour) const;

    std::vector<State> states = {{}};
    size_t is = 0;
    Doing doing = Doing::Nothing;
    Place place = Place::OnChest;
    double up = 0, aside = 0;
    unsigned changes = 0;
};

#endif
