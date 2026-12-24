/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* What a figure wears: put on, taken off, and what is seen of it. */
#include "edit/drawing_board.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include "figure/worn.h"

namespace {

/* the rows with this many squares to a side, around the same middle */
std::vector<std::string> on_side(const std::vector<std::string> &rows, int side)
{
    std::vector<std::string> out((size_t)side, std::string((size_t)side, DrawingBoard::EMPTY));
    const int high = (int)rows.size(), wide = high ? (int)rows[0].size() : 0;

    for (int y = 0; y < high; y++) {
        for (int x = 0; x < wide; x++) {
            const int to_x = x + (side - wide) / 2, to_y = y + (side - high) / 2;

            if (to_x >= 0 && to_x < side && to_y >= 0 && to_y < side) {
                out.at((size_t)to_y).at((size_t)to_x) = rows[(size_t)y][(size_t)x];
            }
        }
    }
    return out;
}

} // namespace

DrawingBoard::State DrawingBoard::from(const Worn *emblem, const std::vector<Material> &materials) const
{
    State out;

    if (!emblem) {
        out.rows = on_side({}, USUAL);
        out.colours = {{"", {226, 222, 206}, 30, 66, 8, 8}};
        out.wide = usual_width(place);
        return out;
    }
    const Drawing &d = emblem->drawing;
    const int wide = (int)d.rows.front().size(), side = std::max({LEAST, wide, (int)d.rows.size()});

    out.rows = on_side(d.rows, side);
    for (const size_t m : d.materials) {
        out.colours.push_back(materials[m]);
    }
    out.wide = d.wide * usual_width(place) / usual_width(emblem->place) * side / wide;
    return out;
}

void DrawingBoard::begin(const Figure &figure, Place at, bool with_his)
{
    const Worn *const his = worn_at(figure, at);

    place = at;
    up = his ? his->drawing.up : 0;
    aside = his ? his->drawing.aside : 0;
    states = {from(with_his ? his : nullptr, figure.materials)};
    is = 0;
    doing = Doing::Nothing;
    changes++;
}

void DrawingBoard::begin_empty()
{
    settle();
    step() = from(nullptr, {});
}

void DrawingBoard::begin_with(const Figure &look)
{
    settle();
    step() = from(fitting(look, place), look.materials);
}

bool DrawingBoard::empty() const
{
    return std::ranges::all_of(now().rows, [](const std::string &r) { return r.find_first_not_of(EMPTY) == r.npos; });
}

/* what comes next begins as it is now */
DrawingBoard::State &DrawingBoard::step()
{
    states.resize(is + 1);
    states.push_back(states.back());
    is++;
    changes++;
    return states[is];
}

void DrawingBoard::set(State &on, int x, int y, char colour) const
{
    const int size = (int)on.rows.size();

    if (x >= 0 && x < size && y >= 0 && y < size) {
        on.rows[(size_t)y][(size_t)x] = colour;
        if (mirrored) {
            on.rows[(size_t)y][(size_t)(size - 1 - x)] = colour;
        }
    }
}

void DrawingBoard::line(int x0, int y0, int x1, int y1, char colour)
{
    const int steps = std::max({std::abs(x1 - x0), std::abs(y1 - y0), 1});
    State next = now();

    for (int i = 0; i <= steps; i++) {
        const double t = (double)i / steps;

        set(next, (int)std::lround(std::lerp(x0, x1, t)), (int)std::lround(std::lerp(y0, y1, t)), colour);
    }
    if (next.rows == now().rows) {
        return;
    }
    if (doing != Doing::Line) {
        step();
        doing = Doing::Line;
    }
    states[is] = next;
    changes++;
}

void DrawingBoard::fill(int x, int y, char colour)
{
    if (x < 0 || x >= side() || y < 0 || y >= side() || at(x, y) == colour) {
        return;
    }
    const char was = at(x, y);
    std::vector<std::pair<int, int>> open = {{x, y}};

    settle();
    State &s = step();

    if (mirrored && at(side() - 1 - x, y) == was) {
        open.push_back({side() - 1 - x, y});
    }
    while (!open.empty()) {
        const auto [cx, cy] = open.back();

        open.pop_back();
        if (cx < 0 || cx >= side() || cy < 0 || cy >= side() || at(cx, cy) != was) {
            continue;
        }
        s.rows[(size_t)cy][(size_t)cx] = colour;
        for (const auto &[dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            open.push_back({cx + dx, cy + dy});
        }
    }
}

void DrawingBoard::resize(int to)
{
    to = std::clamp(to, LEAST, MOST_CELLS);
    if (to == side()) {
        return;
    }
    if (doing != Doing::Resize) {
        step();
        doing = Doing::Resize;
    }
    const State &before = states[is - 1];

    states[is].rows = on_side(before.rows, to);
    states[is].wide = before.wide * to / (double)before.rows.size();
    changes++;
}

size_t DrawingBoard::add_colour()
{
    if (colours().size() < (size_t)MOST_COLOURS) {
        settle();
        State &s = step();

        s.colours.push_back(s.colours.back());
    }
    return colours().size() - 1;
}

void DrawingBoard::set_colour(size_t which, const Material &value)
{
    states[is].colours[which] = value;
    changes++;
}

void DrawingBoard::settle()
{
    doing = Doing::Nothing;
}

void DrawingBoard::undo()
{
    if (can_undo()) {
        settle();
        is--;
        changes++;
    }
}

void DrawingBoard::redo()
{
    if (can_redo()) {
        settle();
        is++;
        changes++;
    }
}

Figure DrawingBoard::look(const std::string &name, bool for_him) const
{
    Figure f;
    Worn w;
    std::string colour = name + " emblem";

    std::ranges::transform(colour, colour.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    f.name = w.name = name;
    w.place = place;
    w.drawing.rows = now().rows;
    w.drawing.wide = now().wide;
    if (for_him) {
        w.drawing.up = up;
        w.drawing.aside = aside;
    }
    for (Material m : now().colours) {
        /* a name of its own: he may have a material called like the emblem, his fur or his cloak */
        m.name = colour + (f.materials.empty() ? "" : " " + std::to_string(f.materials.size() + 1));
        w.drawing.materials.push_back(f.materials.size());
        f.materials.push_back(m);
    }
    f.worn = {w};
    return f;
}
