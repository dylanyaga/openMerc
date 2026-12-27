/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

#include "app/sprite_chooser.h"

#include <cstdio>
#include <filesystem>
#include "imgui.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_cell.h"
#include "app/sprite_label.h"
#include "gfx/art_fit.h"
#include "gfx/art_import.h"

namespace {

/* the picture, or its cells, as sprites with the name from the form; the numbers made, none with the reason in the note */
std::vector<int> make_sprites(const SpriteChoice &choice, SpriteImport &ui, int cols, int rows)
{
    const std::string stem = std::filesystem::path(ui.path).stem().string(), name = ui.name[0] ? ui.name : stem;
    std::vector<SDL_Surface *> pics =
            cols * rows == 1 ? read_pictures({ui.path}, ui.note) : read_sheet(ui.path, cols, rows, ui.note);
    std::vector<Import> things;
    std::vector<int> made;

    for (SDL_Surface *s : pics) {
        things.push_back({pics.size() == 1 ? name : name + "_" + std::to_string(things.size() + 1), s});
    }
    ui.failed = pics.empty() || !add_things(*choice.files, things, made, ui.note);
    if (ui.failed && ui.note.empty()) {
        ui.note = "Every cell is empty.";
    }
    free_frames(pics);
    if (!ui.failed) {
        ui.path[0] = ui.name[0] = 0;
    }
    for (const int nr : made) {
        if (choice.imported) {
            choice.imported(nr);
        }
    }
    return made;
}

/* what the sprites with these numbers are called: "things/lamp", "things/lamp_1 to things/lamp_4" */
std::string names_of(const SpriteChoice &choice, const std::vector<int> &made)
{
    const auto name = [&choice](int nr) {
        return choice.files->sprites().picture(nr)->name;
    };

    return made.size() == 1 ? name(made[0]) : name(made.front()) + " to " + name(made.back());
}

/* "Import a new sprite": a PNG file becomes a sprite and is chosen. Returns its number, or 0 while nothing was imported. */
int import_sprite(const SpriteChoice &choice, SpriteImport &ui)
{
    int made = 0;

    if (!choice.files) {
        return 0;
    }
    if (std::vector<std::string> chosen; ui.dialog.chosen(chosen)) {
        snprintf(ui.path, sizeof(ui.path), "%s", chosen[0].c_str());
    }
    ImGui::TextUnformatted("Import a new sprite from a PNG file");
    ImGui::SetNextItemWidth(-110);
    ImGui::InputTextWithHint("##importpath", "Path of the PNG file", ui.path, sizeof(ui.path));
    same_line_if_fits("Browse...");
    if (ImGui::Button("Browse...")) {
        ui.dialog.png_files(choice.window);
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##importname", "Name, such as items/potions/blue (empty: like the file)", ui.name,
                             sizeof(ui.name));
    ImGui::BeginDisabled(!ui.path[0]);
    if (ImGui::Button("Import and use")) {
        ui.note.clear();
        if (const std::vector<int> one = make_sprites(choice, ui, 1, 1); !one.empty()) {
            made = one[0];
        }
    }
    ImGui::EndDisabled();

    ImGui::TextDisabled("Or cut the picture into equal cells (empty cells are skipped):");
    if (begin_list("##sheet", {{"Columns", 0}, {"Rows", 0}}, false)) {
        ImGui::TableNextRow();
        box_cell();
        ImGui::InputInt("##cols", &ui.sheet_cols, 0);
        box_cell();
        ImGui::InputInt("##rows", &ui.sheet_rows, 0);
        end_list();
    }
    ImGui::BeginDisabled(!ui.path[0]);
    if (ImGui::Button("Cut into sprites")) {
        ui.note.clear();
        if (const std::vector<int> cut = make_sprites(choice, ui, ui.sheet_cols, ui.sheet_rows); !cut.empty()) {
            ui.note = "Created " + names_of(choice, cut);
            made = cut.front();
        }
    }
    ImGui::EndDisabled();
    if (!ui.note.empty()) {
        ImGui::TextColored(ui.failed ? BAD : GOOD, "%s", ui.note.c_str());
    }
    ImGui::Separator();
    if (const int from_pack = pack_import(choice, ui.pack); from_pack > 0 && made == 0) {
        made = from_pack;
    }
    return made;
}

/* what the popup offers: a picture of one's own first, then the sprites there are. The number taken, -1 for none */
int choose_sprite(const SpriteChoice &choice, int current)
{
    SpriteChooser &ui = *choice.chooser;
    int taken = -1;

    if (const int made = import_sprite(choice, ui.import); made > 0) {
        taken = made;
    }
    ImGui::SetNextItemWidth(120);
    ImGui::InputTextWithHint("##sf", "Number", ui.filter, sizeof(ui.filter));
    same_line_if_fits("None (0)");
    if (ImGui::Button("None (0)")) {
        taken = 0;
    }
    same_line_if_fits("Cancel");
    if (ImGui::Button("Cancel")) {
        ImGui::CloseCurrentPopup();
    }
    if (choice.everything) {
        ImGui::Checkbox("Show unused sprites too (including interface pictures)", &ui.unused_too);
    }
    const std::string want = ui.filter;
    std::vector<int> shown;

    for (int nr : ui.unused_too &&choice.everything ? *choice.everything : *choice.sprites) {
        if (want.empty() || std::to_string(nr).find(want) != std::string::npos) {
            shown.push_back(nr);
        }
    }
    sprite_zoom_slider();
    const int columns = sprite_cell_columns();

    ImGui::BeginChild("##sprites");
    sprite_cell_grid((int)shown.size(), columns, 0, [&](int i) {
        const int nr = shown[(size_t)i];
        const Sprite *s = choice.store->get(nr);

        ImGui::PushID(nr);
        if (sprite_cell(s, nr == current)) {
            taken = nr;
        }
        if (ImGui::IsItemHovered()) {
            sprite_cell_tooltip(nr, s);
        }
        if (ImGui::BeginPopupContextItem("##cellmenu")) {
            ImGui::TextDisabled("Sprite %d", nr);
            if (ImGui::MenuItem("Copy number")) {
                ImGui::SetClipboardText(std::to_string(nr).c_str());
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    });
    ImGui::EndChild();
    if (taken >= 0) {
        ImGui::CloseCurrentPopup();
    }
    return taken;
}

/* a button for each sprite of the item that opens the grid of sprites to choose from */
bool sprite_buttons(TomlValue &arr, const SpriteChoice &choice)
{
    SpriteChooser &ui = *choice.chooser;
    bool changed = false;

    for (size_t i = 0; i < arr.array.size(); i++) {
        sprite_chip(*choice.store, (int)arr.array[i].integer, "Unnamed sprite", 48);
        if (ImGui::Button(("Sprite " + std::to_string(i) + "...").c_str())) {
            ui.open_for = (int)i;
            ImGui::OpenPopup("Choose a sprite");
        }
    }
    ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Choose a sprite", nullptr)) {
        TomlValue *const into =
                ui.open_for >= 0 && ui.open_for < (int)arr.array.size() ? &arr.array[(size_t)ui.open_for] : nullptr;
        const int taken = choose_sprite(choice, into ? (int)into->integer : -1);

        if (into && taken >= 0) {
            into->integer = taken;
            changed = true;
        }
        ImGui::EndPopup();
    }
    return changed;
}

} // namespace

bool sprite_field(TomlValue &arr, const SpriteChoice &choice)
{
    return choice.store && choice.sprites && choice.chooser && sprite_buttons(arr, choice);
}

int import_window(const SpriteChoice &choice, bool &open)
{
    int made = 0;

    if (!open) {
        return 0;
    }
    ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Appearing);
    if (ImGui::Begin("Import sprites", &open)) {
        int &last = choice.chooser->last_import;

        if (const int now = import_sprite(choice, choice.chooser->import); now > 0) {
            made = last = now;
        }
        if (choice.files && choice.files->has_file(last)) {
            ImGui::TextColored(GOOD, "Imported as %s", names_of(choice, {last}).c_str());
        }
        ImGui::TextWrapped("Choose a new sprite in an item's sprite chooser. Rename it in the Art workspace.");
    }
    ImGui::End();
    return made;
}
