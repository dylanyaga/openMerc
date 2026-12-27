/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/wardrobe.h"

#include <algorithm>
#include <filesystem>

#include "edit/document.h"
#include "figure/figure_text.h"
#include "figure/worn.h"

namespace fs = std::filesystem;

namespace {

/* all looks in the folder, by name; one that is not there is empty */
std::vector<Figure> read_looks(const fs::path &folder, std::string &err)
{
    std::vector<Figure> out;
    std::error_code ec;

    for (const auto &f : fs::directory_iterator(folder, ec)) {
        Figure look;
        std::string why;

        if (f.path().extension() != ".toml") {
            continue;
        }
        if (load_look(f.path().string(), look, why)) {
            out.push_back(look);
        } else if (err.empty()) {
            err = why;
        }
    }
    std::ranges::sort(out, {}, &Figure::name);
    return out;
}

} // namespace

bool Wardrobe::load(const std::string &figures, std::string &err)
{
    err.clear();
    folder = figures;
    things = read_looks(fs::path(folder) / "wardrobe", err);
    looks = read_looks(fs::path(folder) / "presets", err);
    return err.empty();
}

std::vector<const Figure *> Wardrobe::pieces(Place place, BodyKind kind) const
{
    std::vector<const Figure *> out;

    for (const Figure &f : things) {
        if (fits(f.kind, kind, place) && fitting(f, place)) {
            out.push_back(&f);
        }
    }
    return out;
}

std::string Wardrobe::piece_path(const std::string &name) const
{
    return (fs::path(folder) / "wardrobe" / (file_name(name) + ".toml")).string();
}

Wardrobe::Named Wardrobe::piece_named(const std::string &name) const
{
    Figure piece;
    std::string err;
    std::error_code ec;

    if (file_name(name).empty() || !fs::exists(piece_path(name), ec)) {
        return Named::No;
    }
    return load_look(piece_path(name), piece, err) && fitting(piece, Place::OnChest) ? Named::Emblem : Named::Clothes;
}

bool Wardrobe::save_emblem(const Figure &look, std::string &err)
{
    std::error_code ec;

    if (file_name(look.name).empty()) {
        err = "The name must contain a letter or a digit.";
        return false;
    }
    if (piece_named(look.name) == Named::Clothes) {
        err = "A piece of clothing already has this name.";
        return false;
    }
    fs::create_directories(fs::path(folder) / "wardrobe", ec);
    return save_text(look_toml(look), piece_path(look.name), err) && load(folder, err);
}

std::string Wardrobe::preset_path(const std::string &name) const
{
    return (fs::path(folder) / "presets" / (file_name(name) + ".toml")).string();
}

bool Wardrobe::has_preset(const std::string &name) const
{
    std::error_code ec;

    return !file_name(name).empty() && fs::exists(preset_path(name), ec);
}

bool Wardrobe::save_preset(const Figure &figure, const std::string &name, std::string &err)
{
    if (file_name(name).empty()) {
        err = "The name must contain a letter or a digit.";
        return false;
    }
    Figure look = look_of(figure);
    std::error_code ec;

    look.name = name;
    fs::create_directories(fs::path(folder) / "presets", ec);
    return save_text(look_toml(look), preset_path(name), err) && load(folder, err);
}
