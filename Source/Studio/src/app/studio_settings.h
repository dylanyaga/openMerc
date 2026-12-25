/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Studio's own settings, kept between runs (not content): the widths of the two side panels, the server whose players
   the Players workspace shows, and where the project is if it had to be asked. A file that is missing or unreadable means the defaults; a value outside what a panel can be is brought back into it. */
#ifndef STUDIO_SETTINGS_H
#define STUDIO_SETTINGS_H

#include <string>

inline constexpr float DEFAULT_LEFT_PANEL = 320;
inline constexpr float DEFAULT_RIGHT_PANEL = 400;
inline constexpr float MIN_LEFT_PANEL = 220;
inline constexpr float MIN_RIGHT_PANEL = 260;
inline constexpr float MAX_PANEL = 2000; /* what a stored width is clamped to; the window's size limits it further */

struct StudioSettings {
    float left_panel = DEFAULT_LEFT_PANEL;
    float right_panel = DEFAULT_RIGHT_PANEL;
    std::string server, world; /* merc-server, and the folder with its world.db (server_tool.h) */
    std::string content, gfx;  /* the folders that were named because they could not be found; empty: never asked */

    bool operator==(const StudioSettings &o) const = default;
};

/* the settings in the file; `usual` for what it does not say (or all of them if it cannot be read) */
StudioSettings load_settings(const std::string &path, const StudioSettings &usual = {});
/* written through a .tmp file and a rename; false (and the old file untouched) when that fails */
bool save_settings(const std::string &path, const StudioSettings &s);

#endif
