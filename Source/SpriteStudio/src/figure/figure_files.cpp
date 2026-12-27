/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "figure/figure_text.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

bool read_file(const std::string &path, std::string &text, std::string &err)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream all;

    if (!in || !(all << in.rdbuf())) {
        err = path + ": can't be read";
        return false;
    }
    text = all.str();
    return true;
}

/* `from_toml` makes `out` of the file's text; its error is told with the file's name */
template <class T>
bool load(const std::string &path, bool (*from_toml)(const std::string &, T &, std::string &), T &out, std::string &err)
{
    std::string text;

    if (!read_file(path, text, err)) {
        return false;
    }
    if (!from_toml(text, out, err)) {
        err = path + ": " + err;
        return false;
    }
    return true;
}

/* how he hangs in chains, if there is a file that says it */
bool add_chains(const fs::path &folder, PoseSet &poses, std::string &err)
{
    const std::string path = (folder / (std::string(IN_CHAINS) + ".toml")).string();
    std::error_code ec;
    PoseSet chained;

    if (!fs::exists(path, ec)) {
        return true;
    }
    if (!load(path, poses_from_toml, chained, err)) {
        return false;
    }
    poses.in_chains = chained.stand;
    poses.in_chains->in_irons = true;
    return true;
}

} // namespace

std::string poses_path(const std::string &figure_path, const Figure &figure)
{
    return (fs::path(figure_path).parent_path() / "poses" / (figure.poses + ".toml")).string();
}

bool load_figure(const std::string &path, Figure &figure, PoseSet &poses, std::string &err)
{
    if (!load(path, figure_from_toml, figure, err)) {
        return false;
    }
    const std::string of_poses = poses_path(path, figure);

    return load(of_poses, poses_from_toml, poses, err) &&
           (figure.kind == BodyKind::Spider || add_chains(fs::path(of_poses).parent_path(), poses, err));
}

bool load_look(const std::string &path, Figure &look, std::string &err)
{
    return load(path, look_from_toml, look, err);
}

bool save_text(const std::string &text, const std::string &path, std::string &err)
{
    /* beside it first: a full disk must not cost the file that was there */
    const std::string made = path + ".tmp";
    std::error_code ec;
    std::ofstream file(made, std::ios::binary);

    file << text;
    file.close();
    if (file) {
        fs::rename(made, path, ec);
    }
    if (!file || ec) {
        err = path + ": can't be written";
        fs::remove(made, ec);
        return false;
    }
    return true;
}
