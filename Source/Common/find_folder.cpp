/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "Common/find_folder.h"

#include <SDL3/SDL.h>
#include <filesystem>

std::string find_folder(const std::string &relative_to_program, const std::string &relative_to_cwd)
{
    namespace fs = std::filesystem;
    const char *base = SDL_GetBasePath();
    const std::string candidates[] = {(base ? base : "") + relative_to_program, relative_to_cwd};

    for (const std::string &c : candidates) {
        std::error_code ec;

        if (fs::is_directory(c, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return candidates[0];
}

std::string settings_file(const char *program)
{
    char *const own = SDL_GetPrefPath("openMerc", program);
    const std::string out = own ? std::string(own) + "settings.toml" : "";

    SDL_free(own);
    return out;
}
