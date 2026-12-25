/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Where the two folders Studio works on are: the content of the server and the pictures; and the question for them, when
   they can't be found. */
#ifndef STUDIO_PROJECT_FOLDERS_H
#define STUDIO_PROJECT_FOLDERS_H

#include <string>

#include "Common/ask_folder.h"

struct Project;

struct Folders {
    std::string content, gfx; /* empty: not known */

    bool complete() const;
    /* these, and from `other` what is not known here */
    Folders or_else(const Folders &other) const;
    bool operator==(const Folders &) const = default;
};

/* What of the two is in this folder. It may be one of them, or any folder of an openMerc: its top folder leads to
   both. */
Folders folders_in(const std::string &folder);
/* those of the checkout the program was built in, or was started in */
Folders checkout_folders();
/* The pictures on Studio's buttons: beside the program, else in the openMerc these folders are in; empty if there are
   none (then the buttons are drawn). */
std::string icons_folder(const Folders &folders);
/* those of the openMerc this folder is in; empty if it is in none */
std::string icons_above(const std::string &folder);
/* without what is not there any more */
Folders still_there(const Folders &folders);

/* The question for the folders that are not known. The two may be named one after the other; the answer is good when the
   project there was read. */
class AskProject {
  public:
    AskProject(Project &project, const Folders &known, SDL_Window *over);
    AskProject(const AskProject &) = delete;
    AskProject &operator=(const AskProject &) = delete;

    AskFolder ask;

  private:
    bool good(const std::string &folder, std::string &err);

    Project &project;
    const Folders known;
    Folders named; /* so far, in place of those that were not known */
};

/* reads the project in these folders and says so on the terminal; false with err, and the project as it was */
bool read_project(Project &project, const Folders &folders, std::string &err);

#endif
