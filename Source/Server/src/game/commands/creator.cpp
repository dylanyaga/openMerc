/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The # commands #help lists for this section: the creators' commands (game/commands/chat_command.h).
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "game/god/god.h"

static void run_light(Character c, CommandArgs &a)
{
    game().populator.init_lights();
}

const ChatCommand light_command{
        .name = "light",
        .who = Who::creator,
        .section = &creator_section,
        .summary = "recompute all lights",
        .detail = "Recomputes the light of the whole map.",
        .run = run_light,
};
