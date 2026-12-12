/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "core/compat.h"
#include "app/app.h"
#include "core/common.h"
#include "core/client.h"
#include "app/client_root.h"

void Logout::request_exit(void)
{
    if (do_exit || !maynotquit) {
        app().quit = 1;
        return;
    }
    if (!firstquit) {
        xlog(0, " ");
        xlog(0, "Leaving the game without entering a tavern will make you lose money and possibly life. Click again if "
                "you still want to leave the hard way.");
        xlog(0, "A tavern is located west of the Temple of Skua (the starting point).");
        firstquit = 1;
        return;
    }

    if (!wantquit) {
        client().commands.exit_game();
        wantquit = 1;
        xlog(0, " ");
        xlog(0, "Exit request acknowledged. Please wait for server to enter exit state.");
    }
}
