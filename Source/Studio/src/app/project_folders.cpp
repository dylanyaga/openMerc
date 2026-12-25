/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/project_folders.h"

#include <cstdio>
#include <filesystem>
#include <utility>

#include "Common/find_folder.h"
#include "app/project.h"

namespace fs = std::filesystem;

namespace {

bool is_content(const fs::path &p)
{
    std::error_code ec;

    return fs::is_directory(p / "map", ec);
}

bool is_gfx(const fs::path &p)
{
    SpriteFiles files;
    std::string err;

    return files.scan(p.string(), err);
}

} // namespace

bool Folders::complete() const
{
    return !content.empty() && !gfx.empty();
}

Folders Folders::or_else(const Folders &other) const
{
    return {content.empty() ? other.content : content, gfx.empty() ? other.gfx : gfx};
}

Folders folders_in(const std::string &folder)
{
    std::error_code ec;
    const fs::path here = fs::canonical(folder, ec);
    Folders out;

    if (ec) {
        return out;
    }
    out = {is_content(here) ? here.string() : "", is_gfx(here) ? here.string() : ""};
    for (fs::path p = here; !out.complete(); p = p.parent_path()) {
        for (const char *const sub : {"content", "Source/Server/content"}) {
            if (out.content.empty() && is_content(p / sub)) {
                out.content = (p / sub).make_preferred().string();
            }
        }
        for (const char *const sub : {"Graphics", "Resources/Graphics"}) {
            if (out.gfx.empty() && is_gfx(p / sub)) {
                out.gfx = (p / sub).make_preferred().string();
            }
        }
        if (p == p.parent_path()) {
            break;
        }
    }
    return out;
}

std::string icons_above(const std::string &folder)
{
    std::error_code ec;

    for (fs::path p = fs::weakly_canonical(folder, ec); !p.empty(); p = p.parent_path()) {
        if (const fs::path icons = p / "Source" / "Studio" / "icons"; fs::is_directory(icons, ec)) {
            return icons.string();
        }
        if (p == p.parent_path()) {
            break;
        }
    }
    return "";
}

std::string icons_folder(const Folders &f)
{
    const std::string beside = find_folder("../../icons", "icons"), with_content = icons_above(f.content);
    std::error_code ec;

    return fs::is_directory(beside, ec) ? beside : with_content.empty() ? icons_above(f.gfx) : with_content;
}

Folders still_there(const Folders &f)
{
    return {is_content(f.content) ? f.content : "", is_gfx(f.gfx) ? f.gfx : ""};
}

Folders checkout_folders()
{
    return still_there({find_folder("../../../Server/content", "../Server/content"),
                        find_folder("../../../../Resources/Graphics", "../../Resources/Graphics")});
}

AskProject::AskProject(Project &p, const Folders &k, SDL_Window *over)
    : ask(over, "Where is openMerc?",
          "Studio could not find the game's files. It needs the content (the folder Source/Server/content)\n"
          "and the pictures (Resources/Graphics). The top folder of openMerc leads to both.\n"
          "Your answer is remembered.",
          [this](const std::string &folder, std::string &err) { return good(folder, err); }),
      project(p), known(k)
{}

bool AskProject::good(const std::string &folder, std::string &err)
{
    std::error_code ec;

    if (!fs::is_directory(folder, ec)) {
        err = "There is no folder " + folder;
        return false;
    }
    const Folders here = folders_in(folder), all = known.or_else(here).or_else(named);

    if (all.complete()) {
        named = {}; /* if it can't be read, both are asked again */
        return read_project(project, all, err);
    }
    named = here.or_else(named);
    err = here == Folders{}     ? "Neither the content nor the pictures are in " + folder
          : all.content.empty() ? "The pictures are there. Where is the content?"
                                : "The content is there. Where are the pictures?";
    return false;
}

bool read_project(Project &project, const Folders &folders, std::string &err)
{
    Project fresh;

    fresh.content = folders.content;
    fresh.gfx = folders.gfx;
    printf("loading %s ...\n", fresh.content.c_str());
    if (!fresh.load(err)) {
        return false;
    }
    for (const std::string &w : fresh.warnings) {
        fprintf(stderr, "warning: %s\n", w.c_str());
    }
    printf("%d map chunks, %zu placed items, %zu zones in %.2f s; %d sprite files\n", fresh.map.chunk_files,
           fresh.map.items.size(), fresh.map.zones.size(), fresh.map.load_seconds, fresh.files.count());
    project = std::move(fresh);
    return true;
}
