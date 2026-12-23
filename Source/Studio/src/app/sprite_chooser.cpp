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
#include "imgui.h"
#include "app/colours.h"
#include "app/label_above.h"
#include "app/list_table.h"
#include "app/sprite_cell.h"
#include "app/sprite_label.h"

namespace {

/* "Import a new sprite": a PNG file becomes the next free sprite ui.number (kept for sprites made later) and is chosen.
   Returns the ui.number, or 0 while nothing was imported. */
int import_sprite(const SpriteChoice &choice, SpriteImport &ui)
{
    int made = 0;

    if (!choice.files) {
        return 0;
    }
    if (std::vector<std::string> chosen; ui.dialog.chosen(chosen)) {
        snprintf(ui.path, sizeof(ui.path), "%s", chosen[0].c_str());
    }
    if (ui.number <= 0 || choice.files->has_file(ui.number)) {
        ui.number = choice.files->next_free();
    }
    ImGui::TextUnformatted("Import a new sprite from a PNG file");
    ImGui::SetNextItemWidth(-110);
    ImGui::InputTextWithHint("##importpath", "path of the PNG file", ui.path, sizeof(ui.path));
    same_line_if_fits("Browse...");
    if (ImGui::Button("Browse...")) {
        ui.dialog.png_files(choice.window);
    }
    ImGui::SetNextItemWidth(110);
    ImGui::InputInt("##importnr", &ui.number, 0);
    ImGui::SameLine();
    ImGui::TextDisabled("the number (next free: %d)", choice.files->next_free());
    ImGui::TextDisabled("%d to %d are kept for new sprites; an item holds no more than %d", FIRST_NEW_SPRITE,
                        ITEM_SPRITE_MAX, ITEM_SPRITE_MAX);
    ImGui::BeginDisabled(!ui.path[0]);
    if (ImGui::Button("Import and use it")) {
        ui.failed = !choice.files->import_png(ui.path, ui.number, true, ui.note);
        if (!ui.failed) {
            made = ui.number;
            ui.note.clear();
            ui.path[0] = 0;
            ui.number = 0;
            if (choice.imported) {
                choice.imported(made);
            }
        }
    }
    ImGui::EndDisabled();

    ImGui::TextDisabled("or cut that picture into a sheet of equal cells (empty cells are skipped):");
    if (begin_list("##sheet", {{"columns", 0}, {"rows", 0}}, false)) {
        ImGui::TableNextRow();
        box_cell();
        ImGui::InputInt("##cols", &ui.sheet_cols, 0);
        box_cell();
        ImGui::InputInt("##rows", &ui.sheet_rows, 0);
        end_list();
    }
    ImGui::BeginDisabled(!ui.path[0]);
    if (ImGui::Button("Cut into sprites")) {
        std::vector<int> cut;

        ui.failed = !choice.files->import_sheet(ui.path, ui.sheet_cols, ui.sheet_rows, ui.number, cut, ui.note);
        if (!ui.failed) {
            ui.note = "made sprites " + std::to_string(cut.front()) + " to " + std::to_string(cut.back());
            made = cut.front();
            ui.path[0] = 0;
            ui.number = 0;
            for (int nr : cut) {
                if (choice.imported) {
                    choice.imported(nr);
                }
            }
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

/* a button for each sprite of the item that opens the grid of sprites to choose from */
bool sprite_buttons(TomlValue &arr, const SpriteChoice &choice)
{
    SpriteChooser &ui = *choice.chooser;
    bool changed = false;

    for (size_t i = 0; i < arr.array.size(); i++) {
        sprite_chip(*choice.store, (int)arr.array[i].integer, "unnamed sprite", 48);
        if (ImGui::Button(("sprite " + std::to_string(i) + "...").c_str())) {
            ui.open_for = (int)i;
            ImGui::OpenPopup("Choose a sprite");
        }
    }
    ImGui::SetNextWindowSize(ImVec2(520, 520), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Choose a sprite", nullptr)) {
        TomlValue *const into =
                ui.open_for >= 0 && ui.open_for < (int)arr.array.size() ? &arr.array[(size_t)ui.open_for] : nullptr;
        const auto take = [&](int nr) {
            if (into) {
                into->integer = nr;
                changed = true;
            }
            ImGui::CloseCurrentPopup();
        };

        if (const int made = import_sprite(choice, ui.import); made > 0) {
            take(made);
        }
        ImGui::SetNextItemWidth(120);
        ImGui::InputTextWithHint("##sf", "number", ui.filter, sizeof(ui.filter));
        same_line_if_fits("None (0)");
        if (ImGui::Button("None (0)")) {
            take(0);
        }
        same_line_if_fits("Cancel");
        if (ImGui::Button("Cancel")) {
            ImGui::CloseCurrentPopup();
        }
        if (choice.everything) {
            ImGui::Checkbox("also the sprites nothing uses yet (interface pictures too)", &ui.unused_too);
        }
        const std::vector<int> &list = ui.unused_too && choice.everything ? *choice.everything : *choice.sprites;
        const std::string want = ui.filter;
        std::vector<int> shown;

        for (int nr : list) {
            if (want.empty() || std::to_string(nr).find(want) != std::string::npos) {
                shown.push_back(nr);
            }
        }
        sprite_zoom_slider();
        const int columns = sprite_cell_columns();
        ImGuiListClipper clip;

        ImGui::BeginChild("##sprites");
        clip.Begin(((int)shown.size() + columns - 1) / columns, sprite_cell_height() + ImGui::GetStyle().ItemSpacing.y);
        while (clip.Step()) {
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; row++) {
                for (int col = 0; col < columns && row * columns + col < (int)shown.size(); col++) {
                    const int nr = shown[(size_t)(row * columns + col)];
                    const Sprite *s = choice.store->get(nr);

                    if (col) {
                        ImGui::SameLine();
                    }
                    ImGui::PushID(nr);
                    const bool hit = sprite_cell(s, into && into->integer == nr);

                    if (ImGui::IsItemHovered()) {
                        sprite_cell_tooltip(nr, s);
                    }
                    if (ImGui::BeginPopupContextItem("##cellmenu")) {
                        ImGui::TextDisabled("Sprite %d", nr);
                        if (ImGui::MenuItem("Copy the number")) {
                            ImGui::SetClipboardText(std::to_string(nr).c_str());
                        }
                        ImGui::EndPopup();
                    }
                    if (hit) {
                        take(nr);
                    }
                    ImGui::PopID();
                }
            }
        }
        ImGui::EndChild();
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
        if (last > 0) {
            ImGui::TextColored(GOOD, "Imported as sprite %d", last);
        }
        ImGui::TextWrapped("A new sprite gets the next free number from %d up. Pick it in an item's sprite chooser.",
                           FIRST_NEW_SPRITE);
    }
    ImGui::End();
    return made;
}
