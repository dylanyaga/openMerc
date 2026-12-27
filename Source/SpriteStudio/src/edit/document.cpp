/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "edit/document.h"

#include <algorithm>
#include <filesystem>

#include "figure/figure_text.h"
#include "figure/worn.h"

namespace fs = std::filesystem;

std::string file_name(const std::string &name)
{
    std::string out;

    for (const char c : name) {
        const char small = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;

        if ((small >= 'a' && small <= 'z') || (small >= '0' && small <= '9')) {
            out += small;
        } else if (!out.empty() && out.back() != '_') {
            out += '_';
        }
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    return out;
}

bool Document::open(const std::string &path, std::string &err)
{
    Figure first;
    PoseSet poses;

    if (!load_figure(path, first, poses, err)) {
        return false;
    }
    file = path;
    moves = poses;
    states = {first};
    saved = 0;
    show(0);
    return true;
}

bool Document::save(std::string &err)
{
    if (!save_text(figure_toml(figure()), file, err)) {
        return false;
    }
    saved = at;
    settle();
    return true;
}

bool Document::save_as(const std::string &name, std::string &err)
{
    const std::string word = file_name(name);

    if (word.empty()) {
        err = "The name must contain a letter or a digit.";
        return false;
    }
    const std::string path = (fs::path(file).parent_path() / (word + ".toml")).string();

    if (std::error_code ec; fs::exists(path, ec)) {
        err = "A character with this name already exists.";
        return false;
    }
    Figure renamed = figure();

    renamed.name = name;
    if (!save_text(figure_toml(renamed), path, err)) {
        return false;
    }
    /* the name is not a step that could be undone: the way back leads to him under his new name */
    for (Figure &f : states) {
        f.name = name;
    }
    file = path;
    saved = at;
    show(at);
    return true;
}

double Document::shape(Shape slider) const
{
    return is_open() ? states[at].shape[(size_t)slider] : 100;
}

void Document::set_shape(Shape slider, double percent)
{
    change(SHAPE_SLIDERS[(size_t)slider].name, [&](Figure &f) { f.shape[(size_t)slider] = percent; });
}

void Document::reset_shape()
{
    step([](Figure &f) { f.shape = AS_HE_IS; });
}

void Document::wear(const Figure &look, Place place)
{
    step([&](Figure &f) { put_on(f, look, place); });
}

void Document::take(const Figure &look, const Taken &taken)
{
    step([&](Figure &f) { take_look(f, look, taken); });
}

void Document::tear(Place place, double percent)
{
    change_worn("torn", place, [&](Worn &w) { w.torn = percent; });
}

void Document::put_drawing_on(const Figure &look, Place place)
{
    step([&](Figure &f) { ::put_drawing_on(f, look, place); });
}

void Document::move_emblem(Place place, const Drawing &to)
{
    change_worn("emblem", place, [&](Worn &w) { w.drawing.lie_as(to); });
}

void Document::set_material(size_t material, const Material &value)
{
    change("material " + std::to_string(material), [&](Figure &f) { f.materials.at(material) = value; });
}

void Document::settle()
{
    changing.clear();
}

void Document::change(const std::string &what, const std::function<void(Figure &)> &how)
{
    Figure next = states.at(at);

    how(next);
    if (next == states[at]) {
        return;
    }
    if (changing.empty() || changing != what) {
        /* a new step: what was undone is gone, and with it perhaps the state that is in the file */
        states.resize(at + 1);
        if (saved != NEVER && saved > at) {
            saved = NEVER;
        }
        states.push_back(next);
        at++;
        changing = what;
    } else {
        states[at] = next;
    }
    changes++;
}

void Document::change_worn(const std::string &what, Place place, const std::function<void(Worn &)> &how)
{
    change(what + " " + std::to_string((int)place), [&](Figure &f) {
        const auto worn = std::ranges::find(f.worn, place, &Worn::place);

        if (worn != f.worn.end()) {
            how(*worn);
        }
    });
}

void Document::step(const std::function<void(Figure &)> &how)
{
    settle();
    change("", how);
    settle();
}

void Document::show(size_t state)
{
    at = state;
    changes++;
    settle();
}

void Document::undo()
{
    if (can_undo()) {
        show(at - 1);
    }
}

void Document::redo()
{
    if (can_redo()) {
        show(at + 1);
    }
}
