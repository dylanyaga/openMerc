/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* The frame of an "add new ..." wizard: a window over the editor with named steps, Back, Next and Cancel, and a
   last button that makes the thing. The caller draws the current step between wizard_begin and wizard_end. */
#ifndef STUDIO_WIZARD_H
#define STUDIO_WIZARD_H

struct Wizard {
    bool opening = false; /* set by start(): the window opens at the next wizard_begin */
    bool open = false;
    int step = 0;
    void start()
    {
        opening = true;
        step = 0;
    }
};

enum class WizardEnd {
    None,
    Finished,
    Cancelled
};

/* true while the window is up: then draw step `w.step` and call wizard_end */
bool wizard_begin(Wizard &w, const char *title, const char *const *steps, int count, float width = 600,
                  float height = 520);
/* the buttons. `blocker` is why Next (or Finish) cannot be pressed yet, or nullptr */
WizardEnd wizard_end(Wizard &w, int count, const char *finish, const char *blocker);

#endif
