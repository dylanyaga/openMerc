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

static void run_build(Character c, CommandArgs &a)
{
    int cn = c.nr();
    auto &arg = a.arg;
    god_build(Character(cn), atoi(arg[1]));
}

const ChatCommand build_command{
        .name = "build",
        .who = Who::creator,
        .section = &creator_section,
        .args = "<mode>",
        .summary = "build mode",
        .detail = "Fills your backpack with building tools (0: map flags and grounds; other numbers: sets of walls and "
                  "objects) and keeps your own items meanwhile. #build 0 in build mode ends it.",
        .run = run_build,
};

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
