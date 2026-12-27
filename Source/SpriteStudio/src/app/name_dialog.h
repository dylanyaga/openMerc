/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* A dialog that asks for the name of something new. */
#ifndef FIGURES_NAME_DIALOG_H
#define FIGURES_NAME_DIALOG_H

#include <functional>
#include <string>

class NameDialog {
  public:
    struct Wording {
        const char *about, *save;                        /* what is made; the button */
        const char *taken = nullptr, *replace = nullptr; /* what is said instead if there is one of that name */
    };
    /* it comes up with this name in it */
    void begin(const std::string &first);
    /* `is_taken`: is there one of this name? `save`: false with err, and it goes on asking. True once it is saved. */
    bool show(const Wording &wording, const std::function<bool(const std::string &)> &is_taken,
              const std::function<bool(const std::string &, std::string &)> &save);

  private:
    std::string name, problem;
    bool taken = false; /* there is one of this name */
};

#endif
