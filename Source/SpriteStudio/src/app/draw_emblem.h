/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The grid somebody draws an emblem on, with the character wearing it beside the grid. */
#ifndef FIGURES_DRAW_EMBLEM_H
#define FIGURES_DRAW_EMBLEM_H

#include <string>

#include "app/textures.h"
#include "draw/picture.h"
#include "edit/document.h"
#include "edit/drawing_board.h"
#include "edit/wardrobe.h"

class DrawEmblem {
  public:
    /* The grid comes up for this place, which is seen best from this facing: with the emblem he has there, or empty. */
    void begin(const Document &document, Place at, int facing, bool with_his);
    /* what its window shows; true once when the emblem is saved and he wears it */
    bool show(Document &document, Wardrobe &wardrobe, Textures &textures);

  private:
    enum class Tool {
        Draw,
        Erase,
        Fill
    };

    void grid();
    void draw_grid(ImVec2 from, float square, int x, int y) const;
    void tools();
    void colours();
    void change_colour();
    void begin_with(const Wardrobe &wardrobe);
    void preview(const Document &document, Textures &textures);
    bool save(Document &document, Wardrobe &wardrobe);

    DrawingBoard board;
    Place place = Place::OnChest;
    int facing = 0;
    BodyKind kind = BodyKind::Person; /* of who it is drawn for */
    std::string name, problem;
    Wardrobe::Named name_used_by = Wardrobe::Named::No;
    Tool tool = Tool::Draw;
    size_t colour = 0;          /* that is drawn with */
    int last_x = 0, last_y = 0; /* the square the mouse was on */
    unsigned drawn = 0;         /* the board's revision these show */
    Picture straight, turned;   /* him, from where the emblem is seen best, and a little to the side of that */
};

#endif
