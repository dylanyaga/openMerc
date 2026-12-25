/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What Studio and Sprite Studio show when they can't find their folders: the question where they are. */
#ifndef OPENMERC_COMMON_ASK_FOLDER_H
#define OPENMERC_COMMON_ASK_FOLDER_H

#include <SDL3/SDL.h>
#include <functional>
#include <string>

#include "Common/file_dialog.h"

class AskFolder {
  public:
    /* true if this folder is the answer; else false with what is wrong with it, and the question stays */
    using Good = std::function<bool(const std::string &folder, std::string &err)>;

    AskFolder(SDL_Window *over, std::string title, std::string text, Good good);
    /* everything of one frame */
    void frame();
    /* shows it until it is answered; false if the window is closed instead. With `screenshot` it saves a picture of the
       question there and is not answered. */
    bool wait(SDL_Renderer *renderer, const std::string &screenshot);

    bool answered = false, quit = false; /* quit: he would rather not */
    FileDialog dialog;

  private:
    void look();

    SDL_Window *window;
    std::string title, text;
    Good good;
    std::string folder, problem; /* as typed or chosen; what is wrong with it */
};

#endif
