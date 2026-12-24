/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The system's file dialog. It answers some time later and from another thread; the panel that opened it asks each frame
   whether it has. */
#ifndef OPENMERC_COMMON_FILE_DIALOG_H
#define OPENMERC_COMMON_FILE_DIALOG_H

#include <SDL3/SDL.h>
#include <memory>
#include <string>
#include <vector>

class FileDialog {
  public:
    FileDialog();
    /* choose one PNG file, or several with `many` */
    void png_files(SDL_Window *window, bool many = false);
    void folder(SDL_Window *window);
    /* where to write a file, `name` offered */
    void save(SDL_Window *window, const std::string &name);
    /* true once for each answer: the paths chosen, in the order of their names (a cancelled dialog gives none) */
    bool chosen(std::vector<std::string> &paths);

    /* what SDL calls with the answer; `ticket` is what new_ticket() gave */
    static void SDLCALL done(void *ticket, const char *const *list, int filter);
    void *new_ticket() const;

  private:
    struct Answer;
    std::shared_ptr<Answer> answer; /* shared with a dialog that is still open when the panel is gone */
};

#endif
