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
 * The root of the client's game-side state: there is one (client()), as the
 * server has game(). The infrastructure is App (app/app.h). So far it holds
 * the settings merc.toml keeps, the login, the
 * connection, the world copy, the chat line, the input state, leaving
 * the game, the game screen, the frame counts and the layout.
 */
#ifndef OPENMERC_CLIENT_ROOT_H
#define OPENMERC_CLIENT_ROOT_H

#include "app/settings.h"
#include "app/login.h"
#include "game/art_forms.h"
#include "game/layout.h"
#include "game/world_copy.h"
#include "net/connection.h"
#include "net/commands.h"
#include "game/chat.h"
#include "game/input_state.h"
#include "game/logout.h"
#include "game/screen_state.h"
#include "game/frame_stats.h"
#include "game/purse.h"
#include "game/spells.h"
#include "game/stat_sheet.h"
#include "game/autowalk.h"
#include "game/interp.h"
#include "game/item_tip.h"
#include "game/quest_log.h"
#include "game/quest_page.h"

class Client {
  public:
    Settings settings;
    Login login;
    Connection net;       /* the connection to the server */
    Commands commands;    /* what the client tells the server */
    WorldCopy world;      /* what the server has told */
    Chat chat;            /* the line being typed, the log's scrolling */
    InputState input;     /* the mouse, the cursor, what is highlighted or selected */
    Logout logout;        /* leaving the game */
    StatSheet stats;      /* what the Stats window lists, the points being put in */
    ScreenState screen;   /* the game screen between frames */
    FrameStats frames;    /* the frame loop's counts */
    ArtForms forms;       /* what the pictures are to the light */
    Layout layout;        /* display: where the panels are */
    Autowalk autowalk;    /* the compass: which square is hovered */
    Purse purse;          /* the purse's window: amounts typed, what is focused */
    Interp interp;        /* smooth movement between ticks (the extra frames) */
    ItemTip item_tip;     /* the tooltip over an item: what was asked and answered */
    QuestLog quest_log;   /* the quests taken, and the window that lists them */
    QuestPage quest_page; /* the quest window over the world */

    /* the one Client (client()) replaced by a new one, as at the start of
       the process (the unit tests start a case from it) */
    static void reset(void);
};

extern Client the_client;

inline Client &client(void)
{
    return the_client;
}

#endif
