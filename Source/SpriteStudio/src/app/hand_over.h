/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What is asked when the finished character leaves the program: for the game, or as pictures in a folder. */
#ifndef FIGURES_HAND_OVER_H
#define FIGURES_HAND_OVER_H

#include <SDL3/SDL.h>
#include <string>

#include "Common/file_dialog.h"
#include "edit/in_game.h"
#include "edit/whole_set.h"

class HandOver {
  public:
    HandOver(SDL_Renderer *renderer, std::string graphics);

    /* the question comes up: begins to draw the character, or him in chains */
    void begin_game(const Document &document, CastAs cast);
    void begin_folder(const Document &document);
    /* what the question's window shows. True once when the pictures of the game are others now. */
    bool game(Document &document);
    void folder(const Document &document);
    /* the number of its first picture in the game; 0: it is not there */
    int first() const
    {
        return place.first;
    }

  private:
    void begin(const Document &document, CastAs cast);
    /* the pictures, or nullptr while they are being drawn; shows how far they are and what is wrong */
    const PictureSet *drawn();
    void close_button(const char *name);
    /* what putting it in the game will do, and what can be done with it then */
    void what_will_happen(const std::string &name) const;
    void what_now() const;

    SDL_Renderer *renderer;
    std::string graphics;
    WholeSet set;
    CastAs as = CastAs::Character;
    InGame place;
    FileDialog dialog;
    std::string into; /* the folder */
    std::string problem;
    bool done = false;
};

#endif
