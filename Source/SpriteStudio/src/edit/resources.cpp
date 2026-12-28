/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/resources.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "Common/toml.h"
#include "figure/figure_text.h"

namespace fs = std::filesystem;

std::optional<Resources> resources_in(const std::string &folder, std::string &err)
{
    std::error_code ec;

    if (folder.empty() || !fs::is_directory(folder, ec)) {
        err = "There is no folder " + folder;
        return std::nullopt;
    }
    for (const fs::path &p : {fs::path(folder), fs::path(folder) / "Resources", fs::path(folder) / ".."}) {
        const fs::path here = fs::weakly_canonical(p, ec);
        const Resources r{(here / "Figures").string(), (here / "Sprites").string()};

        if (fs::is_directory(r.figures, ec) && fs::is_directory(r.graphics, ec)) {
            if (first_character(r.figures).empty()) {
                err = "There are no characters in " + r.figures;
                return std::nullopt;
            }
            return r;
        }
    }
    err = "The folders Figures and Sprites are not in " + folder;
    return std::nullopt;
}

Resources find_resources(const std::string &program_folder, const std::string &chosen)
{
    const fs::path program(program_folder);
    std::string err;

    for (const std::string &folder : {(program / "Resources").string(), (program / "../../../../Resources").string(),
                                      std::string("Resources"), chosen}) {
        if (const auto found = resources_in(folder, err)) {
            return *found;
        }
    }
    return {};
}

std::string first_character(const std::string &figures)
{
    std::error_code ec;
    std::string first;

    for (const auto &f : fs::directory_iterator(figures, ec)) {
        const std::string path = f.path().string();

        if (f.path().filename() == "mercenary.toml") {
            return path;
        }
        if (f.path().extension() == ".toml" && (first.empty() || path < first)) {
            first = path;
        }
    }
    return first;
}

std::string remembered_folder(const std::string &settings)
{
    std::ifstream in(settings, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    TomlTable table;
    std::string err;
    const TomlValue *const folder = toml_parse(text, table, err) ? toml_find(table, "resources") : nullptr;

    return folder ? folder->string : ""; /* a number has no text */
}

bool remember_folder(const std::string &settings, const std::string &folder, std::string &err)
{
    return save_text(
            "# openMerc Sprite Studio: the Resources folder that was chosen\nresources = " + toml_quote(folder) + "\n",
            settings, err);
}
