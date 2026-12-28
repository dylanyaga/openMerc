/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/open_folder.h"

#include <cctype>
#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

std::string folder_url(const std::string &folder)
{
    const std::string path = fs::absolute(folder).lexically_normal().generic_string();
    std::string url = path.starts_with("/") ? "file://" : "file:///"; /* a drive's letter comes first */

    for (const char c : path) {
        const auto byte = (unsigned char)c;

        if (std::isalnum(byte) || std::string("/:-._~").find(c) != std::string::npos) {
            url += c;
        } else {
            char code[4];

            snprintf(code, sizeof(code), "%%%02X", byte);
            url += code;
        }
    }
    return url;
}
