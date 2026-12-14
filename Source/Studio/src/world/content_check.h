/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/* Looks at the folder Studio is about to edit, and at whether a game server is running. */
#ifndef STUDIO_CONTENT_CHECK_H
#define STUDIO_CONTENT_CHECK_H

#include <string>
#include <vector>

struct ContentCheck {
    std::vector<std::string> errors;   /* Studio must not start on this folder */
    std::vector<std::string> warnings; /* it can, but the user should know */
};

/* the folder exists, holds map chunk files, and (a probe file is made and removed) can be written */
ContentCheck check_content_folder(const std::string &dir);

/* process ids of running merc-server programs (Linux: /proc; empty elsewhere, the server does not run there) */
std::vector<int> running_servers();

/* what to tell the user when servers run, or "" */
std::string server_warning(const std::vector<int> &pids);

#endif
