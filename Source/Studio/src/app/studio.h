/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* Studio's window: the menus, the keys, the rail, the two side panels, the map between them with what lies over it, the
   status line and the questions. What is edited, and what is selected, is the Desk's. */
#ifndef STUDIO_STUDIO_H
#define STUDIO_STUDIO_H

#include <string>
#include "app/desk.h"
#include "app/goto_panel.h"
#include "app/minimap_window.h"
#include "app/studio_settings.h"

class Studio {
  public:
    /* the panels' widths and which server are kept in `settings_file` between runs; empty: the defaults, and nothing is
       written */
    Studio(Desk &desk, const std::string &settings_file);
    /* these folders had to be asked for (empty: that one not): the next start looks there */
    void remember(const std::string &content, const std::string &gfx);

    bool running = true;

    /* everything between ImGui's NewFrame and Render; `dt` in seconds */
    void frame(float dt);
    /* asks first when there are unsaved changes */
    void quit();

    /* the part of the window the map fills, and where a tile's middle is in the window */
    SDL_FRect map_area() const;
    Vec tile_on_screen(int x, int y) const;
    /* the middle of the window is the map, not a table editor */
    bool on_map() const;

  private:
    enum class Ask {
        Nothing,
        Quit,
        Reload,
        Restore
    };

    Desk &d;
    MinimapWindow minimap;
    GotoUi go_to;
    std::string settings_file;
    StudioSettings settings, saved_settings;
    Ask asked = Ask::Nothing;
    bool open_question = false; /* opened where the popup is, not inside a menu's ID scope */
    bool open_issues = false, open_unsaved = false, import_open = false;
    double fps = 0;
    int tip_x = -1, tip_y = -1; /* the tile the tooltip is for, and since when the cursor stays on it */
    double tip_since = 0;

    void menus();
    void keys();
    void view_keys();
    void delete_key();
    void clipboard_keys();
    void escape_key();
    void left_panel();
    void right_panel();
    void grips();
    void middle();
    void status_line();
    void tooltip();
    /* the questions and lists that open over the rest */
    void unsaved_question();
    void issue_list();
    void unsaved_list();
    void go_to_popup();
    void context_menu();
    void map(float dt);
    Mouse mouse() const;

    void ask(Ask what);
    void answer(Ask what);
    void check();
};

#endif
