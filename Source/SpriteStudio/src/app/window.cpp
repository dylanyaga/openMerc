/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
#include "app/window.h"

#include <cmath>
#include <filesystem>

#include "app/choose_character.h"
#include "app/shape_panel.h"
#include "app/undo_keys.h"
#include "app/widgets.h"

namespace {

constexpr float SIDE = 290; /* the width of the panels left and right */

constexpr ImGuiWindowFlags PANEL = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;

template <class F> void panel(const char *id, ImVec2 at, ImVec2 size, F contents)
{
    ImGui::SetNextWindowPos(at);
    ImGui::SetNextWindowSize(size);
    if (ImGui::Begin(id, nullptr, PANEL)) {
        contents();
    }
    ImGui::End();
}

} // namespace

const Window::DialogRow Window::DIALOGS[] = {
        {Dialog::Open, "Open character", &Window::begin_open, &Window::show_open},
        {Dialog::Compare, "Compare with", &Window::begin_compare, &Window::show_compare},
        {Dialog::NewCharacter, "New character", &Window::begin_new_character, &Window::show_new_character},
        {Dialog::NewPreset, "New preset", &Window::begin_new_preset, &Window::show_new_preset},
        {Dialog::DrawEmblem, "Draw emblem", nullptr, &Window::show_draw_emblem},
        {Dialog::Game, "Export to game", &Window::begin_game, &Window::show_game},
        {Dialog::GameInChains, "Export to game in chains", &Window::begin_game_in_chains, &Window::show_game},
        {Dialog::Folder, "Export pictures to folder", &Window::begin_folder, &Window::show_folder},
        {Dialog::NotSaved, "Unsaved changes", &Window::begin_not_saved, &Window::show_not_saved},
};

Window::Window(SDL_Renderer *renderer, std::string figures_folder, std::string graphics)
    : figures(std::move(figures_folder)), textures(renderer, graphics), hand_over(renderer, graphics),
      stage_view(stage), wearing(wardrobe, draw_emblem), comparison(graphics)
{
    wardrobe.load(figures, problem);
}

bool Window::open(const std::string &path, std::string &err)
{
    return document.open(path, err);
}

bool Window::compare_with(const std::string &sprite, std::string &err)
{
    return comparison.with(sprite, err);
}

void Window::quit()
{
    leave(Leave::Quit);
}

/* after a question if there is something to lose */
void Window::leave(Leave how)
{
    leaving = how;
    if (document.dirty()) {
        next = Dialog::NotSaved;
    } else {
        leave_now();
    }
}

void Window::leave_now()
{
    if (leaving == Leave::Quit) {
        running = false;
    } else {
        problem.clear();
        open(wanted, problem);
    }
}

void Window::save()
{
    problem.clear();
    document.save(problem);
}

void Window::file_menu()
{
    const bool is_open = document.is_open();
    const auto item = [&](const char *name, const char *keys, Dialog dialog, bool enabled) {
        if (ImGui::MenuItem(name, keys, false, enabled)) {
            next = dialog;
        }
    };

    item("Open...", "Ctrl+O", Dialog::Open, true);
    if (ImGui::MenuItem("Save", "Ctrl+S", false, document.dirty())) {
        save();
    }
    item("Save as new character...", nullptr, Dialog::NewCharacter, is_open);
    ImGui::Separator();
    item("Export to game...", "Ctrl+E", Dialog::Game, is_open);
    item("Export to game in chains...", nullptr, Dialog::GameInChains, is_open && document.poses().in_chains);
    item("Export pictures to folder...", nullptr, Dialog::Folder, is_open);
    ImGui::Separator();
    if (ImGui::MenuItem("Quit")) {
        quit();
    }
}

void Window::menus()
{
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu("File")) {
        file_menu();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, document.can_undo())) {
            document.undo();
        }
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, document.can_redo())) {
            document.redo();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Floor")) {
        stage_view.floor_menu();
        ImGui::EndMenu();
    }
    if (document.is_open()) {
        ImGui::Separator();
        ImGui::TextUnformatted(document.figure().name.c_str());
        if (document.dirty()) {
            ImGui::TextColored(GOOD, "(unsaved)");
        }
    }
    show_problem(problem);
    ImGui::EndMainMenuBar();
}

void Window::keys()
{
    const ImGuiIO &io = ImGui::GetIO();

    if (io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId)) {
        return;
    }
    if (io.KeyCtrl) {
        if (const UndoKey key = undo_key(); key != UndoKey::None) {
            key == UndoKey::Undo ? document.undo() : document.redo();
        } else if (ImGui::IsKeyPressed(ImGuiKey_S, false) && document.dirty()) {
            save();
        } else if (ImGui::IsKeyPressed(ImGuiKey_O, false)) {
            next = Dialog::Open;
        } else if (ImGui::IsKeyPressed(ImGuiKey_E, false) && document.is_open()) {
            next = Dialog::Game;
        }
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
        stage.playing = !stage.playing;
    } else if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
        stage.step(1);
    } else if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
        stage.step(-1);
    }
}

void Window::tabs()
{
    struct Row {
        Tab tab;
        const char *name;
        bool for_people = false; /* what it holds is */
    };
    static constexpr Row TABS[] = {{Tab::Shape, "Shape"},
                                   {Tab::Limbs, "Limbs", true},
                                   {Tab::Clothes, "Clothes", true},
                                   {Tab::Emblems, "Emblems"},
                                   {Tab::Presets, "Presets"}};
    constexpr float GAP = 3;
    const bool spider = document.figure().kind == BodyKind::Spider;
    float room = ImGui::GetContentRegionAvail().x + GAP; /* what the words leave of it */
    std::vector<Row> shown;

    for (const Row &t : TABS) {
        if (!spider || !t.for_people) {
            shown.push_back(t);
            room -= ImGui::CalcTextSize(t.name).x + GAP;
        } else if (tab == t.tab) {
            tab = Tab::Shape;
        }
    }
    for (const Row &t : shown) {
        if (t.tab != Tab::Shape) {
            ImGui::SameLine(0, GAP);
        }
        if (choice(spider && t.tab == Tab::Emblems ? "Markings" : t.name, tab == t.tab,
                   ImVec2(std::floor(ImGui::CalcTextSize(t.name).x + room / (float)shown.size()), 26))) {
            tab = t.tab;
        }
    }
    ImGui::Spacing();
}

void Window::left_panel()
{
    tabs();
    switch (tab) {
    case Tab::Shape:
        shape_panel(document);
        break;
    case Tab::Limbs:
        wearing.limbs(document, textures);
        break;
    case Tab::Clothes:
        wearing.clothes(document, textures);
        break;
    case Tab::Emblems:
        if (wearing.emblems(document, textures)) {
            next = Dialog::DrawEmblem;
        }
        break;
    case Tab::Presets:
        if (wearing.presets(document, textures)) {
            next = Dialog::NewPreset;
        }
        break;
    }
}

void Window::right_panel()
{
    colours.show(document);
    ImGui::Dummy(ImVec2(0, 14));
    if (comparison.panel(textures, problem)) {
        next = Dialog::Compare;
    }
}

void Window::begin_open()
{
    characters = characters_in(figures);
}

void Window::show_open()
{
    if (const std::string path = choose_character(characters, document.path(), textures); !path.empty()) {
        wanted = path;
        leave(Leave::Open);
    }
}

void Window::begin_compare()
{
    comparison.begin();
}

void Window::show_compare()
{
    comparison.choose(textures, problem);
}

void Window::begin_new_character()
{
    new_character.begin("");
}

void Window::show_new_character()
{
    /* the name of one that is there is refused as it is saved */
    new_character.show(
            {"Creates a new character file from the current one.", "Create"}, [](const std::string &) { return false; },
            [&](const std::string &name, std::string &err) { return document.save_as(name, err); });
}

void Window::begin_new_preset()
{
    new_preset.begin(document.figure().name);
}

void Window::show_new_preset()
{
    if (new_preset.show(
                {"Saves the clothes, colours and body shape for use on other characters.", "Save",
                 "A preset with this name already exists.", "Replace"},
                [&](const std::string &name) { return wardrobe.has_preset(name); },
                [&](const std::string &name, std::string &err) {
                    return wardrobe.save_preset(document.figure(), name, err);
                })) {
        wearing.wardrobe_changed();
    }
}

void Window::show_draw_emblem()
{
    if (draw_emblem.show(document, wardrobe, textures)) {
        wearing.wardrobe_changed();
    }
}

void Window::begin_game()
{
    hand_over.begin_game(document, CastAs::Character);
}

void Window::begin_game_in_chains()
{
    hand_over.begin_game(document, CastAs::InChains);
}

void Window::show_game()
{
    game_changed |= hand_over.game(document);
}

void Window::begin_folder()
{
    hand_over.begin_folder(document);
}

void Window::show_folder()
{
    hand_over.folder(document);
}

void Window::begin_not_saved()
{
    save_problem.clear();
}

void Window::show_not_saved()
{
    bool go_on = false;

    ImGui::Text("Save changes to %s?", document.figure().name.c_str());
    show_problem(save_problem);
    if (ImGui::Button("Save")) {
        save();
        save_problem = problem;
        go_on = problem.empty();
    }
    ImGui::SameLine();
    go_on |= ImGui::Button("Discard");
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || go_on) {
        ImGui::CloseCurrentPopup();
    }
    if (go_on) {
        leave_now();
    }
}

void Window::dialogs()
{
    const ImVec2 middle(ImGui::GetIO().DisplaySize.x / 2, ImGui::GetIO().DisplaySize.y / 2);
    const Dialog now = next;

    next = Dialog::None;
    for (const DialogRow &d : DIALOGS) {
        if (d.dialog == now) {
            if (d.begin) {
                (this->*d.begin)();
            }
            ImGui::OpenPopup(d.title);
        }
    }
    for (const DialogRow &d : DIALOGS) {
        ImGui::SetNextWindowPos(middle, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(d.title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            (this->*d.show)();
            ImGui::EndPopup();
        }
    }
}

void Window::frame(double seconds)
{
    stage.pass(seconds);
    if (game_changed) { /* now, while no picture of theirs waits to be drawn */
        game_changed = false;
        textures.forget_files();
        if (comparison.sprite() == hand_over.sprite()) { /* the character beside ours is itself */
            comparison.with(std::string(comparison.sprite()), problem);
        }
    }
    menus();
    keys();

    const float top = ImGui::GetFrameHeight();
    const ImVec2 all(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y - top);

    if (document.is_open()) {
        panel("shape", ImVec2(0, top), ImVec2(SIDE, all.y), [&] { left_panel(); });
        panel("look", ImVec2(all.x - SIDE, top), ImVec2(SIDE, all.y), [&] { right_panel(); });
        panel("middle", ImVec2(SIDE, top), ImVec2(all.x - 2 * SIDE, all.y),
              [&] { stage_view.show(document, comparison.pictures(), textures); });
    }
    dialogs();
    if (!ImGui::IsAnyItemActive()) {
        document.settle();
    }
}
