/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* How Studio and Sprite Studio begin and end: the window (SDL3 and ImGui), and why there is none. */
#ifndef OPENMERC_COMMON_UI_WINDOW_H
#define OPENMERC_COMMON_UI_WINDOW_H

#include <SDL3/SDL.h>
#include <string>

/* SDL's window with ImGui on it, for as long as this is there: whatever was begun is ended again, also when the window
   could not be opened */
class UiWindow {
  public:
    /* `id` is the app id the desktop matches to the launcher (its name and icon) */
    UiWindow(const char *title, const char *id, int width, int height, SDL_WindowFlags more_flags = 0);
    ~UiWindow();
    UiWindow(const UiWindow &) = delete;
    UiWindow &operator=(const UiWindow &) = delete;

    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr; /* null: there is no window, and `problem` says why */
    std::string problem;
};

/* Says why the program cannot go on: in the terminal, and in a message box if `box` (who starts it from an icon sees no
   terminal; a script must not wait for a click). Returns the exit status. */
int cannot_go_on(const char *title, const std::string &why, bool box);

#endif
