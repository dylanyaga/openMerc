/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The Players workspace: the list of the world's players, the record of the chosen one, and what can be done with them. The
   players are not content: they live in the server's database, and every change goes straight to the server (server_tool.h),
   past Studio's undo and save. */
#ifndef STUDIO_PLAYER_PANEL_H
#define STUDIO_PLAYER_PANEL_H

#include <string>
#include <vector>
#include "Common/file_dialog.h"
#include "app/item_panel.h"
#include "app/server_tool.h"

struct PlayerRow {
    int number = 0;
    std::string name;
    long long experience = 0;
    bool online = false;
    long long last_logout = 0; /* seconds since 1970, 0 = never */
};

struct PlayerUi {
    std::vector<PlayerRow> rows; /* as the server told them last */
    bool listed = false;         /* the list was asked for */
    char filter[64] = {};
    int selected = 0;     /* the player's number, 0 = none */
    TomlTable record;     /* the whole record of that player */
    TomlTable form, base; /* what of it can be set, as edited and as it is */
    std::string note;     /* the server's last word */
    bool note_bad = false;
    FileDialog save_dialog;
};

/* the lines of `merc-server players` */
std::vector<PlayerRow> player_rows(const std::string &text);
/* the fields of `form` that differ from `base`, as merc-server player-set reads them: sprites by name */
std::string player_changes(TomlTable form, TomlTable base, const SpriteIds &ids);

/* that player's record is asked for */
void choose_player(PlayerUi &ui, ServerTool &server, int number);
/* each frame, in every workspace: takes the server's answers */
void player_answer(const MapData &map, const SpriteIds &ids, PlayerUi &ui, ServerTool &server, const ServerAnswer &a);
/* the left panel: which server, and the list */
void player_list(PlayerUi &ui, ServerTool &server);
/* the middle: the record's fields */
void player_form(const MapData &map, const SpriteIds &ids, PlayerUi &ui, ServerTool &server,
                 const SpriteChoice &choice);
/* the right panel: who it is, the login file, new keys */
void player_details(PlayerUi &ui, ServerTool &server, SDL_Window *window);

#endif
