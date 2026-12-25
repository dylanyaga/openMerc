/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What the window shows when the Resources folder can't be found: the question where it is. */
#ifndef FIGURES_ASK_FOLDER_H
#define FIGURES_ASK_FOLDER_H

#include <SDL3/SDL.h>
#include <optional>
#include <string>

#include "Common/file_dialog.h"
#include "edit/resources.h"

/* where the answer is kept for the next time; empty if there is no place for it */
std::string settings_file();

class AskFolder {
  public:
    explicit AskFolder(SDL_Window *over);
    /* everything of one frame */
    void frame();

    std::optional<Resources> found; /* once the answer is a good one */
    bool quit = false;              /* he would rather not */
    FileDialog dialog;

  private:
    void look();

    SDL_Window *window;
    std::string folder, problem; /* as typed or chosen; what is wrong with it */
};

#endif
