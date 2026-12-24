/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/project.h"

#include "world/content_check.h"

bool Project::load_art(std::string &err)
{
    SpriteFiles there;
    ArtLibrary library;

    if (!there.scan(gfx, err) || !library.load(gfx, err)) {
        return false;
    }
    for (const Art &a : library.entries) {
        there.hold(a.first, a.count);
    }
    files = std::move(there);
    art = std::move(library);
    return true;
}

bool Project::load(std::string &err)
{
    if (!load_art(err)) {
        return false;
    }
    const ContentCheck folder = check_content_folder(content);

    warnings = folder.warnings;
    if (!folder.errors.empty()) {
        err.clear();
        for (const std::string &e : folder.errors) {
            err += (err.empty() ? "" : "\n") + e;
        }
        return false;
    }
    return map.load(content, err);
}
