/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/character_files.h"

#include <algorithm>
#include <filesystem>

#include "draw/character_set.h"
#include "draw/parallel.h"
#include "figure/figure_text.h"

namespace fs = std::filesystem;

std::vector<CharacterFile> characters_in(const std::string &figures)
{
    std::vector<CharacterFile> found;
    std::error_code ec;

    for (const auto &f : fs::directory_iterator(figures, ec)) {
        if (f.path().extension() == ".toml") {
            found.push_back({f.path().string(), {}});
        }
    }
    std::ranges::sort(found, {}, &CharacterFile::path);
    for_each_index(found.size(), cores(1), [&](size_t i) {
        Figure figure;
        PoseSet poses;
        std::string err;

        if (load_figure(found[i].path, figure, poses, err)) {
            found[i].picture = draw_figure(figure, poses.stand, facing_yaw(DX_UP));
        } else {
            found[i].path.clear();
        }
    });
    std::erase_if(found, [](const CharacterFile &f) { return f.path.empty(); });
    return found;
}
