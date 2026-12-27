/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/draw_emblem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

#include "app/colour_editor.h"
#include "app/cut_out.h"
#include "app/undo_keys.h"
#include "app/widgets.h"
#include "draw/character_set.h"
#include "edit/stage.h"
#include "figure/worn.h"

namespace {

constexpr float GRID = 416, BESIDE = 328, COLOURS = 264;
constexpr ImU32 LINE = IM_COL32(52, 54, 68, 255), MIDDLE = IM_COL32(110, 114, 140, 255),
                UNDER_MOUSE = IM_COL32(255, 210, 90, 255);

/* the facing beside this one */
int a_little_to_the_side(int facing)
{
    const auto at = std::ranges::find(STAGE_FACINGS, facing) - std::begin(STAGE_FACINGS);

    return STAGE_FACINGS[(size_t)(at + 1) % std::size(STAGE_FACINGS)];
}

} // namespace

void DrawEmblem::begin(const Document &document, Place at, int seen_from, bool with_his)
{
    const Worn *const his = with_his ? worn_at(document.figure(), at) : nullptr;

    place = at;
    facing = seen_from;
    kind = document.figure().kind;
    board.begin(document.figure(), at, with_his);
    name = his ? his->name : "";
    problem.clear();
    tool = Tool::Draw;
    colour = 0;
    drawn = 0;
}

/* the squares, and what the mouse does to them */
void DrawEmblem::grid()
{
    const ImVec2 from = ImGui::GetCursorScreenPos(), mouse = ImGui::GetIO().MousePos;
    const int side = board.side();
    const float square = GRID / (float)side;
    const int x = (int)std::floor((mouse.x - from.x) / square), y = (int)std::floor((mouse.y - from.y) / square);

    ImGui::InvisibleButton("##grid", ImVec2(GRID, GRID),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);

    const bool erase = tool == Tool::Erase || ImGui::IsMouseDown(ImGuiMouseButton_Right);
    const char with = erase ? DrawingBoard::EMPTY : (char)('1' + colour);

    if (ImGui::IsItemActivated()) {
        last_x = x;
        last_y = y;
        if (tool == Tool::Fill && !erase) {
            board.fill(x, y, with);
        }
    }
    if (ImGui::IsItemActive() && (tool != Tool::Fill || erase)) {
        board.line(last_x, last_y, x, y, with);
        last_x = x;
        last_y = y;
    }
    if (ImGui::IsItemDeactivated()) {
        board.settle();
    }

    draw_grid(from, square, ImGui::IsItemHovered() ? x : -1, y);
}

/* `x`, `y`: the square under the mouse */
void DrawEmblem::draw_grid(ImVec2 from, float square, int x, int y) const
{
    const int side = board.side();
    ImDrawList &d = *ImGui::GetWindowDrawList();
    const auto corner = [&](int cx, int cy) {
        return ImVec2(from.x + std::round((float)cx * square), from.y + std::round((float)cy * square));
    };

    d.AddRectFilled(from, corner(side, side), PICTURE_BACK);
    for (int cy = 0; cy < side; cy++) {
        for (int cx = 0; cx < side; cx++) {
            if (const char c = board.at(cx, cy); c != DrawingBoard::EMPTY) {
                d.AddRectFilled(corner(cx, cy), corner(cx + 1, cy + 1),
                                ImGui::GetColorU32(shown(board.colours()[(size_t)(c - '1')].colour)));
            }
        }
    }
    const auto lines = [&](int i, ImU32 c) {
        d.AddLine(corner(i, 0), corner(i, side), c);
        d.AddLine(corner(0, i), corner(side, i), c);
    };

    for (int i = 0; i <= side; i++) {
        lines(i, LINE);
    }
    /* the middle, or the squares in the middle, to draw around */
    lines(side / 2, MIDDLE);
    lines((side + 1) / 2, MIDDLE);
    if (x >= 0 && x < side && y >= 0 && y < side) {
        d.AddRect(corner(x, y), corner(x + 1, y + 1), UNDER_MOUSE);
        if (board.mirrored) {
            d.AddRect(corner(side - 1 - x, y), corner(side - x, y + 1), UNDER_MOUSE);
        }
    }
}

void DrawEmblem::tools()
{
    static constexpr struct {
        Tool tool;
        const char *name, *help;
    } TOOLS[] = {{Tool::Draw, "Draw", "Hold the left button and draw. The right button always erases"},
                 {Tool::Erase, "Erase", "Makes squares empty: the cloth is seen there"},
                 {Tool::Fill, "Fill", "A click fills everything that is joined and alike"}};

    for (const auto &t : TOOLS) {
        if (choice(t.name, tool == t.tool)) {
            tool = t.tool;
        }
        help(t.help);
        ImGui::SameLine(0, 4);
    }
    ImGui::Dummy(ImVec2(8, 1));
    ImGui::SameLine(0, 4);

    const UndoKey key = undo_key();

    ImGui::BeginDisabled(!board.can_undo());
    if (ImGui::Button("Undo") || key == UndoKey::Undo) {
        board.undo();
    }
    ImGui::EndDisabled();
    help("Ctrl+Z");
    ImGui::SameLine(0, 4);
    ImGui::BeginDisabled(!board.can_redo());
    if (ImGui::Button("Redo") || key == UndoKey::Redo) {
        board.redo();
    }
    ImGui::EndDisabled();
    help("Ctrl+Y");
    ImGui::Checkbox("both halves alike", &board.mirrored);
    help("What you draw on the left is drawn on the right too");

    int side = board.side();

    label("squares", 72);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::SliderInt("##squares", &side, DrawingBoard::LEAST, MOST_CELLS, "%d", ImGuiSliderFlags_NoInput)) {
        board.resize(side);
    }
    if (ImGui::IsItemDeactivated()) {
        board.settle();
    }
    help("To each side. On the chest, two of 16 make about one pixel of the game: small things get lost");
}

void DrawEmblem::colours()
{
    colour = std::min(colour, board.colours().size() - 1);
    ImGui::SeparatorText("Colours");
    for (size_t i = 0; i < board.colours().size(); i++) {
        const std::string number = "colour " + std::to_string(i + 1);

        if (i == colour) {
            ImGui::PushStyleColor(ImGuiCol_Border, UNDER_MOUSE);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 3);
        }
        const bool clicked = ImGui::ColorButton(number.c_str(), shown(board.colours()[i].colour),
                                                ImGuiColorEditFlags_NoTooltip, ImVec2(24, 24));

        if (i == colour) {
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
        }
        if (clicked) {
            colour = i;
            tool = tool == Tool::Erase ? Tool::Draw : tool;
        }
        ImGui::SameLine(0, 4);
    }
    bool change = false;

    if (board.colours().size() < (size_t)DrawingBoard::MOST_COLOURS) {
        if (ImGui::Button("+", ImVec2(24, 24))) {
            colour = board.add_colour();
            change = true;
        }
        help("One more colour");
    } else {
        ImGui::NewLine();
    }
    if (ImGui::Button("Change this colour...") || change) {
        ImGui::OpenPopup("colour");
    }
    change_colour();
}

/* the editor of the chosen colour, once its popup is open */
void DrawEmblem::change_colour()
{
    /* beside the grid's window: what is drawn changes with it */
    ImGui::SetNextWindowPos(ImVec2(std::min(ImGui::GetIO().DisplaySize.x / 2 + (GRID + BESIDE) / 2 + 28,
                                            ImGui::GetIO().DisplaySize.x - COLOURS),
                                   ImGui::GetIO().DisplaySize.y / 2 - GRID / 2));
    if (ImGui::BeginPopup("colour")) {
        Material m = board.colours()[colour];

        m.name = "Colour " + std::to_string(colour + 1);
        colour_editor(m);
        m.name = board.colours()[colour].name;
        if (!(m == board.colours()[colour])) {
            board.set_colour(colour, m);
        }
        ImGui::EndPopup();
    }
}

void DrawEmblem::begin_with(const Wardrobe &wardrobe)
{
    label("start from", 88);
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##start", "choose...")) {
        if (ImGui::Selectable("an empty grid")) {
            board.begin_empty();
        }
        for (const Figure *look : wardrobe.pieces(place, kind)) {
            if (ImGui::Selectable(look->name.c_str())) {
                board.begin_with(*look);
            }
        }
        ImGui::EndCombo();
    }
    help("Instead of what is drawn; Undo brings it back");
}

/* the character with it on */
void DrawEmblem::preview(const Document &document, Textures &textures)
{
    if (drawn != board.revision()) {
        Figure with_it = document.figure();

        put_drawing_on(with_it, board.look("New", true), place);
        const Surface surface = figure_surface(with_it, document.poses().stand);

        straight = draw_surface(surface, facing_yaw(facing));
        turned = draw_surface(surface, facing_yaw(a_little_to_the_side(facing)));
        drawn = board.revision();
    }
    const auto show_picture = [&](const char *where, const Picture &p, Cut cut, ImVec2 size) {
        const auto [from, to] = cut_out(p, cut);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList *const d = ImGui::GetWindowDrawList();

        d->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), PICTURE_BACK);
        {
            const Sharp sharp(d);

            d->AddImage(textures.in_place(where, p), at, ImVec2(at.x + size.x, at.y + size.y), from, to);
        }
        ImGui::Dummy(size);
    };

    ImGui::SeparatorText("On him");
    show_picture("emblem straight", straight, Cut::Trunk, ImVec2(140, 160));
    ImGui::SameLine(0, 4);
    show_picture("emblem turned", turned, Cut::Trunk, ImVec2(140, 160));
    ImGui::SameLine(0, 4);
    show_picture("emblem small", straight, Cut::Middle, ImVec2(36, 64));
    help("As large as in the game");
}

bool DrawEmblem::save(Document &document, Wardrobe &wardrobe)
{
    problem.clear();
    Figure look = board.look(name, false);

    look.kind = kind == BodyKind::Spider ? kind : BodyKind::Person; /* a lizard's emblem is for everybody */
    if (!wardrobe.save_emblem(look, problem)) {
        return false;
    }
    document.put_drawing_on(board.look(name, true), place);
    return true;
}

bool DrawEmblem::show(Document &document, Wardrobe &wardrobe, Textures &textures)
{
    bool saved = false;

    ImGui::BeginGroup();
    grid();
    ImGui::EndGroup();
    ImGui::SameLine(0, 12);
    if (ImGui::BeginChild("beside", ImVec2(BESIDE, GRID))) {
        tools();
        begin_with(wardrobe);
        colours();
        preview(document, textures);
    }
    ImGui::EndChild();
    ImGui::Separator();

    const Typed typed = text_box("##name", "its name", name, 200, 40);

    if (ImGui::IsWindowAppearing() || typed != Typed::Nothing) {
        name_used_by = wardrobe.piece_named(name);
    }
    const bool ready = !board.empty() && !name.empty() && name_used_by != Wardrobe::Named::Clothes;

    ImGui::SameLine();
    ImGui::BeginDisabled(!ready);
    /* Enter is not enough to replace something */
    if (ImGui::Button(name_used_by == Wardrobe::Named::Emblem ? "Replace it" : "Save it") ||
        (typed == Typed::Entered && ready && name_used_by == Wardrobe::Named::No)) {
        saved = save(document, wardrobe);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (saved || ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (!problem.empty()) {
        ImGui::TextColored(BAD, "%s", problem.c_str());
    } else if (name_used_by == Wardrobe::Named::Emblem) {
        ImGui::TextColored(BAD, "There is an emblem of this name.");
    } else if (name_used_by == Wardrobe::Named::Clothes) {
        ImGui::TextColored(BAD, "A piece of clothing has this name.");
    } else {
        ImGui::TextDisabled("%s", board.empty() ? "Draw something first." : name.empty() ? "It needs a name." : "");
    }
    return saved;
}
