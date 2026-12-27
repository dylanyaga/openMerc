/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The character being worked on: its file, what was changed, and the way back. */
#ifndef FIGURES_DOCUMENT_H
#define FIGURES_DOCUMENT_H

#include <functional>
#include <string>
#include <vector>

#include "figure/figure.h"
#include "figure/pose.h"
#include "figure/worn.h"

class Document {
  public:
    /* false with err, and what was open stays */
    bool open(const std::string &path, std::string &err);
    /* the figure goes into its file; its poses, which others share, are never written */
    bool save(std::string &err);
    /* another character from here on: a file of its own beside this one, named after it. Refused if there is one. */
    bool save_as(const std::string &name, std::string &err);

    bool is_open() const
    {
        return !states.empty();
    }
    const std::string &path() const
    {
        return file;
    }
    /* as he is now, with his sliders and what he wears: what is drawn and saved */
    const Figure &figure() const
    {
        return is_open() ? states[at] : nobody;
    }
    const PoseSet &poses() const
    {
        return moves;
    }
    /* another number after every change of the figure */
    unsigned revision() const
    {
        return changes;
    }

    double shape(Shape slider) const;
    void set_shape(Shape slider, double percent);
    void reset_shape();
    void set_material(size_t material, const Material &value);
    /* what the look has at this place; nothing there if it has nothing */
    void wear(const Figure &look, Place place);
    /* the look's shape, its clothes with their colours, or both */
    void take(const Figure &look, const Taken &taken);
    void tear(Place place, double percent); /* what he has at this place */
    /* an emblem somebody drew, with its colours */
    void put_drawing_on(const Figure &look, Place place);
    /* the emblem at this place gets the width and the spot of this one */
    void move_emblem(Place place, const Drawing &to);

    /* A slider that is dragged changes him in many small steps, which go back as one. This ends it: the next change is
       one of its own. */
    void settle();
    bool can_undo() const
    {
        return at > 0;
    }
    bool can_redo() const
    {
        return at + 1 < states.size();
    }
    void undo();
    void redo();
    bool dirty() const
    {
        return is_open() && at != saved;
    }

  private:
    static constexpr size_t NEVER = (size_t)-1;

    void change(const std::string &what, const std::function<void(Figure &)> &how);
    /* the same of what he has at this place, if he has something there */
    void change_worn(const std::string &what, Place place, const std::function<void(Worn &)> &how);
    /* a change that is a step of its own */
    void step(const std::function<void(Figure &)> &how);
    void show(size_t state);

    std::string file;
    PoseSet moves;
    Figure nobody;
    std::vector<Figure> states; /* the way he came, and what was undone */
    size_t at = 0, saved = 0;   /* among them */
    std::string changing;       /* what the last state is still changing */
    unsigned changes = 0;
};

/* the file name for a character of this name: small letters, digits and _; empty if it has none of them */
std::string file_name(const std::string &name);

#endif
